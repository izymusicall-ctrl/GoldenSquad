import json
import io
import os
import tempfile
import threading
import unittest
from contextlib import redirect_stdout
from functools import partial
from http.server import ThreadingHTTPServer
from urllib.error import HTTPError
from urllib.request import Request, urlopen

from tools.auth_server import AuthDatabase, AuthRequestHandler, main


class AuthServerTests(unittest.TestCase):
    def setUp(self):
        self.temp_dir = tempfile.TemporaryDirectory()
        database = AuthDatabase(os.path.join(self.temp_dir.name, "accounts.sqlite3"))
        handler = partial(AuthRequestHandler)
        self.server = ThreadingHTTPServer(("127.0.0.1", 0), handler)
        self.server.database = database
        self.thread = threading.Thread(target=self.server.serve_forever)
        self.thread.start()
        self.base_url = "http://127.0.0.1:{}/api".format(self.server.server_address[1])

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.thread.join()
        self.temp_dir.cleanup()

    def post(self, endpoint, payload):
        request = Request(
            self.base_url + "/" + endpoint,
            data=json.dumps(payload).encode("utf-8"),
            headers={"Content-Type": "application/json"},
            method="POST",
        )
        try:
            response = urlopen(request)
        except HTTPError as error:
            response = error
        with response:
            return response.status, json.loads(response.read().decode("utf-8"))

    def test_register_sign_in_check_and_logout(self):
        status, created = self.post(
            "login",
            {"name": "Player_1", "password": "secret1", "register": True},
        )
        self.assertEqual(status, 200)
        self.assertTrue(created["created"])
        self.assertEqual(len(created["token"]), 64)

        status, signed_in = self.post(
            "login",
            {"name": "player_1", "password": "secret1"},
        )
        self.assertEqual(status, 200)
        self.assertFalse(signed_in["created"])
        self.assertEqual(signed_in["name"], "Player_1")

        session = {"name": created["name"], "token": created["token"]}
        self.assertEqual(self.post("check", session)[0], 200)
        self.assertEqual(self.post("logout", session)[0], 200)
        self.assertEqual(self.post("check", session)[0], 401)

    def test_registration_rejects_wrong_password_for_taken_name(self):
        self.post("login", {"name": "Player", "password": "secret1", "register": True})

        status, response = self.post(
            "login",
            {"name": "player", "password": "different", "register": True},
        )

        self.assertEqual(status, 401)
        self.assertEqual(response["error"], "wrong_password")

    def test_login_rejects_invalid_nickname(self):
        status, response = self.post(
            "login",
            {"name": "no", "password": "secret1"},
        )

        self.assertEqual(status, 400)
        self.assertEqual(response["error"], "invalid_request")

    def test_request_logs_redact_password_and_session_token(self):
        with self.assertLogs("goldensquad.auth", level="INFO") as captured:
            status, response = self.post(
                "login",
                {"name": "Player", "password": "do-not-log-this", "register": True},
            )
        self.assertEqual(status, 200)

        logs = "\n".join(captured.output)
        self.assertIn("request from", logs)
        self.assertIn("<redacted>", logs)
        self.assertNotIn("do-not-log-this", logs)
        self.assertNotIn(response["token"], logs)

    def test_print_db_option_outputs_all_tables(self):
        database_path = os.path.join(self.temp_dir.name, "accounts.sqlite3")
        AuthDatabase(database_path).login(
            {"name": "Player", "password": "secret1", "register": True},
        )
        output = io.StringIO()

        with redirect_stdout(output):
            main(["--print_db", "--database", database_path])

        tables = json.loads(output.getvalue())
        self.assertEqual(tables["accounts"][0]["name"], "Player")
        self.assertIn("password_hash", tables["accounts"][0])
        self.assertEqual(tables["sessions"][0]["account_id"], tables["accounts"][0]["id"])


if __name__ == "__main__":
    unittest.main()
