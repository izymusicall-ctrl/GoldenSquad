#!/usr/bin/env python3
"""Local SQLite-backed account API for testing the GoldenSquad launcher."""

import argparse
from contextlib import contextmanager
import hashlib
import hmac
import json
import logging
import re
import secrets
import sqlite3
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer


MAX_BODY_SIZE = 4096
MIN_PASSWORD_LENGTH = 6
MAX_PASSWORD_BYTES = 128
PBKDF2_ITERATIONS = 310_000
TOKEN_PATTERN = re.compile(r"[0-9a-fA-F]{64}\Z")
NAME_PATTERN = re.compile(r"[A-Za-z0-9_]{3,16}\Z")
LOGGER = logging.getLogger("goldensquad.auth")
REDACTED_FIELDS = {
    "password",
    "password_hash",
    "password_salt",
    "token",
    "token_hash",
    "access_token",
    "refresh_token",
    "authorization",
}


def redact_secrets(value):
    if isinstance(value, dict):
        return {
            key: "<redacted>" if key.lower() in REDACTED_FIELDS else redact_secrets(item)
            for key, item in value.items()
        }
    if isinstance(value, list):
        return [redact_secrets(item) for item in value]
    return value


def json_default(value):
    if isinstance(value, bytes):
        return value.hex()
    raise TypeError("Unsupported JSON value: {}".format(type(value).__name__))


class AuthDatabase:
    def __init__(self, path):
        self.path = path
        with self.connect() as connection:
            connection.execute("PRAGMA journal_mode = WAL")
            connection.executescript(
                """
                CREATE TABLE IF NOT EXISTS accounts (
                    id INTEGER PRIMARY KEY,
                    name TEXT NOT NULL COLLATE NOCASE UNIQUE,
                    password_salt BLOB NOT NULL,
                    password_hash BLOB NOT NULL
                );
                CREATE TABLE IF NOT EXISTS sessions (
                    token_hash TEXT PRIMARY KEY,
                    account_id INTEGER NOT NULL REFERENCES accounts(id) ON DELETE CASCADE
                );
                """
            )

    @contextmanager
    def connect(self):
        connection = sqlite3.connect(self.path, timeout=10)
        try:
            connection.execute("PRAGMA foreign_keys = ON")
            with connection:
                yield connection
        finally:
            connection.close()

    def login(self, payload):
        name, password, registering = self.validate_login(payload)
        with self.connect() as connection:
            connection.execute("BEGIN IMMEDIATE")
            account = connection.execute(
                "SELECT id, name, password_salt, password_hash FROM accounts WHERE name = ?",
                (name,),
            ).fetchone()

            created = False
            if account is None:
                if not registering:
                    return self.refusal(404, "account_not_found", "No account has that nickname")
                salt = secrets.token_bytes(16)
                password_hash = self.hash_password(password, salt)
                cursor = connection.execute(
                    "INSERT INTO accounts (name, password_salt, password_hash) VALUES (?, ?, ?)",
                    (name, salt, password_hash),
                )
                account = (cursor.lastrowid, name, salt, password_hash)
                created = True
            elif not hmac.compare_digest(
                self.hash_password(password, account[2]),
                account[3],
            ):
                return self.refusal(401, "wrong_password", "The password is incorrect")

            token = secrets.token_hex(32)
            connection.execute(
                "INSERT INTO sessions (token_hash, account_id) VALUES (?, ?)",
                (hashlib.sha256(token.encode("ascii")).hexdigest(), account[0]),
            )
            return 200, {
                "ok": True,
                "name": account[1],
                "token": token,
                "created": created,
            }

    def check(self, payload):
        name, token = self.validate_session(payload)
        with self.connect() as connection:
            session = connection.execute(
                """
                SELECT accounts.name
                FROM sessions
                JOIN accounts ON accounts.id = sessions.account_id
                WHERE sessions.token_hash = ? AND accounts.name = ?
                """,
                (self.hash_token(token), name),
            ).fetchone()
        if session is None:
            return self.refusal(401, "invalid_session", "The session is invalid or has expired")
        return 200, {"ok": True}

    def logout(self, payload):
        name, token = self.validate_session(payload)
        with self.connect() as connection:
            cursor = connection.execute(
                """
                DELETE FROM sessions
                WHERE token_hash = ? AND account_id = (
                    SELECT id FROM accounts WHERE name = ?
                )
                """,
                (self.hash_token(token), name),
            )
        if cursor.rowcount == 0:
            return self.refusal(401, "invalid_session", "The session is invalid or has expired")
        return 200, {"ok": True}

    def print_all(self):
        tables = {}
        with self.connect() as connection:
            for table, order in (("accounts", "id"), ("sessions", "token_hash")):
                cursor = connection.execute("SELECT * FROM {} ORDER BY {}".format(table, order))
                columns = [description[0] for description in cursor.description]
                tables[table] = [dict(zip(columns, row)) for row in cursor.fetchall()]
        print(json.dumps(tables, ensure_ascii=False, indent=2, default=json_default))

    @staticmethod
    def validate_login(payload):
        if not isinstance(payload, dict):
            raise ValueError("The request body must be a JSON object")
        name = payload.get("name")
        password = payload.get("password")
        registering = payload.get("register", False)
        if not isinstance(name, str) or not NAME_PATTERN.fullmatch(name):
            raise ValueError("Nickname must contain 3 to 16 letters, digits or underscores")
        if not isinstance(password, str):
            raise ValueError("Password must be a string")
        try:
            password_bytes = password.encode("utf-8")
        except UnicodeEncodeError as error:
            raise ValueError("Password must be valid UTF-8") from error
        if len(password_bytes) < MIN_PASSWORD_LENGTH or len(password_bytes) > MAX_PASSWORD_BYTES:
            raise ValueError("Password must be at least 6 characters and at most 128 UTF-8 bytes")
        if not isinstance(registering, bool):
            raise ValueError("The register field must be a boolean")
        return name, password_bytes, registering

    @staticmethod
    def validate_session(payload):
        if not isinstance(payload, dict):
            raise ValueError("The request body must be a JSON object")
        name = payload.get("name")
        token = payload.get("token")
        if not isinstance(name, str) or not NAME_PATTERN.fullmatch(name):
            raise ValueError("Nickname must contain 3 to 16 letters, digits or underscores")
        if not isinstance(token, str) or not TOKEN_PATTERN.fullmatch(token):
            raise ValueError("Session token must contain 64 hexadecimal characters")
        return name, token

    @staticmethod
    def hash_password(password, salt):
        return hashlib.pbkdf2_hmac("sha256", password, salt, PBKDF2_ITERATIONS)

    @staticmethod
    def hash_token(token):
        return hashlib.sha256(token.encode("ascii")).hexdigest()

    @staticmethod
    def refusal(status, error, message):
        return status, {"ok": False, "error": error, "message": message}


class AuthRequestHandler(BaseHTTPRequestHandler):
    server_version = "GoldenSquadAuth/1.0"

    def do_POST(self):
        payload = self.read_payload()
        if payload is None:
            return
        LOGGER.info(
            "request from %s POST %s: %s",
            self.client_address[0],
            self.path,
            json.dumps(redact_secrets(payload), ensure_ascii=False),
        )

        endpoints = {
            "/api/login": self.server.database.login,
            "/api/check": self.server.database.check,
            "/api/logout": self.server.database.logout,
        }
        operation = endpoints.get(self.path)
        if operation is None:
            self.send_json(404, {"ok": False, "error": "not_found", "message": "Endpoint not found"})
            return

        try:
            status, response = operation(payload)
        except ValueError as error:
            self.send_json(400, {"ok": False, "error": "invalid_request", "message": str(error)})
            return
        except sqlite3.Error:
            LOGGER.exception("Database request failed")
            self.send_json(
                500,
                {"ok": False, "error": "server_error", "message": "The account server encountered an error"},
            )
            return
        self.send_json(status, response)

    def read_payload(self):
        content_length = self.headers.get("Content-Length")
        try:
            size = int(content_length)
        except (TypeError, ValueError):
            self.send_json(400, {"ok": False, "error": "invalid_request", "message": "Invalid Content-Length"})
            return None
        if size < 0 or size > MAX_BODY_SIZE:
            self.send_json(413, {"ok": False, "error": "request_too_large", "message": "Request body is too large"})
            return None
        try:
            payload = json.loads(self.rfile.read(size).decode("utf-8"))
        except (UnicodeDecodeError, json.JSONDecodeError):
            self.send_json(400, {"ok": False, "error": "invalid_json", "message": "Request body must be valid JSON"})
            return None
        if not isinstance(payload, dict):
            self.send_json(400, {"ok": False, "error": "invalid_request", "message": "The request body must be a JSON object"})
            return None
        return payload

    def send_json(self, status, payload):
        LOGGER.info(
            "response to %s %s: %s",
            status,
            self.path,
            json.dumps(redact_secrets(payload), ensure_ascii=False),
        )
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, format_string, *args):
        LOGGER.info("%s - %s", self.address_string(), format_string % args)


class AuthHTTPServer(ThreadingHTTPServer):
    daemon_threads = True
    allow_reuse_address = True

    def __init__(self, address, database):
        super().__init__(address, AuthRequestHandler)
        self.database = database


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1", help="interface to listen on (default: localhost only)")
    parser.add_argument("--port", type=int, default=25566, help="port to listen on (default: 25566)")
    parser.add_argument("--database", default="auth.sqlite3", help="SQLite database file")
    parser.add_argument("--print_db", action="store_true", help="print all database rows and exit")
    args = parser.parse_args(argv)

    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    database = AuthDatabase(args.database)
    if args.print_db:
        database.print_all()
        return
    with AuthHTTPServer((args.host, args.port), database) as server:
        LOGGER.info("Listening on http://%s:%d", args.host, args.port)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            LOGGER.info("Shutting down")


if __name__ == "__main__":
    main()
