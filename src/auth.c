#include "auth.h"
#include "files.h"
#include "net.h"
#include "json/json.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AUTH_RESPONSE_MAX (64 * 1024)
#define AUTH_HANDOFF      ".goldensquad/auth.txt"
#define UNREACHABLE_TEXT  "The account server is unavailable, try again later"

void auth_wipe(void *data, usize size)
{
    FDS_ASSERT(data || size == 0, "Invalid arguments to auth_wipe()");
    volatile u8 *bytes = data;
    for (usize i = 0; i < size; i++)
        bytes[i] = 0;
}

// Copies text from the server for the log and the screen, so control
// characters (a newline faking a log line) become spaces.
static void copy_printable(char *dst, usize cap, SV sv)
{
    usize n = sv.count < cap - 1 ? sv.count : cap - 1;
    for (usize i = 0; i < n; i++)
        dst[i] = (u8)sv.data[i] < 0x20 || sv.data[i] == 0x7F ? ' ' : sv.data[i];
    dst[n] = '\0';
}

// Requests
// ================================================================================================================

// {"name": name, <key>: secret}, plus "register": true for a login. The JSON
// arena holds a copy of the secret, so it is wiped before it is freed.
static SB request_body(const char *name, const char *key, const char *secret, bool registering)
{
    Json doc = json_new_cap(4 * KB);
    doc.root = json_object();
    json_object_put(&doc, &doc.root, "name", json_string(&doc, name));
    json_object_put(&doc, &doc.root, key, json_string(&doc, secret));
    if (registering)
        json_object_put(&doc, &doc.root, "register", json_bool(true));
    SB body = json_stringify(&doc.root);
    auth_wipe(doc.arena.data, doc.arena.offset);
    json_free(&doc);
    return body;
}

static void body_free(SB *body)
{
    auth_wipe(body->items, body->capacity);
    sb_free(body);
}

// POSTs `body` to <server>/api/<endpoint>. On AUTH_OK `answer` holds the
// parsed reply, which the caller frees; otherwise `message` says why, and on
// AUTH_REFUSED `code` holds the server's error code ("wrong_password").
static AuthResult request(const char *server, const char *endpoint, const SB *body, Json *answer, char *message,
                          usize cap, char code_out[32])
{
    code_out[0] = '\0';
    char url[AUTH_SERVER_CAP + 32];
    const s32 n = snprintf(url, sizeof(url), "%s/api/%s", server, endpoint);
    if (n <= 0 || (usize)n >= sizeof(url))
    {
        snprintf(message, cap, "The account server address is too long");
        return AUTH_UNREACHABLE;
    }
    FdsHttpContext *http = fds_http_context_create();
    if (!http)
    {
        snprintf(message, cap, "Could not start a network connection");
        return AUTH_UNREACHABLE;
    }
    FdsHttpOptions options = net_options();
    options.connect_timeout_ms = 8000;
    options.timeout_ms = 15000;
    options.max_download_size = AUTH_RESPONSE_MAX;
    void *data = NULL;
    usize size = 0;
    const FdsHttpResponse response = fds_http_post_mem(http, url, "application/json; charset=utf-8", body->items,
                                                       body->count, &data, &size, &options);
    fds_http_context_destroy(http);
    if ((response.result != FDS_HTTP_OK && response.result != FDS_HTTP_HTTP_ERROR) || !data)
    {
        fds_log(FWARN, "%s: %s", url, net_error(&response));
        if (data)
            auth_wipe(data, size);
        free(data);
        snprintf(message, cap, UNREACHABLE_TEXT);
        return AUTH_UNREACHABLE;
    }

    *answer = json_parse_sv((SV){.count = size, .data = data});
    // The answer to a login holds the new session.
    auth_wipe(data, size);
    free(data);
    if (!answer->ok || !json_is(&answer->root, JSON_OBJECT))
    {
        // A proxy's error page, or a server that is not the account API.
        fds_log(FWARN, "%s answered HTTP %ld without valid JSON", url, response.http_status);
        json_free(answer);
        snprintf(message, cap, UNREACHABLE_TEXT);
        return AUTH_UNREACHABLE;
    }
    if (response.result == FDS_HTTP_OK && json_get_bool(&answer->root, "ok", 0))
        return AUTH_OK;

    const SV text = json_get_string(&answer->root, "message", "");
    const SV code = json_get_string(&answer->root, "error", "");
    copy_printable(code_out, 32, code);
    fds_log(FINFO, "%s refused: HTTP %ld, %s", url, response.http_status, code_out);
    if (text.count > 0)
        copy_printable(message, cap, text);
    else
        snprintf(message, cap, "The account server refused (%s)", code_out);
    json_free(answer);
    return response.http_status >= 500 ? AUTH_UNREACHABLE : AUTH_REFUSED;
}

static bool valid_name(SV name)
{
    if (name.count == 0 || name.count > NICK_LIMIT)
        return false;
    for (usize i = 0; i < name.count; i++)
    {
        const char c = name.data[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    }
    return true;
}

bool auth_valid_token(SV token)
{
    return token.count == AUTH_TOKEN_SIZE - 1 && sv_is_hex(token);
}

static bool same_name_ignoring_case(SV a, const char *b)
{
    if (a.count != strlen(b))
        return false;
    for (usize i = 0; i < a.count; i++)
    {
        char x = a.data[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
        if (y >= 'A' && y <= 'Z') y += 'a' - 'A';
        if (x != y)
            return false;
    }
    return true;
}

AuthResult auth_login(const char *server, const char *name, const char *password, bool registering, Account *out,
                      char *message, usize cap)
{
    FDS_ASSERT(server && name && password && out && message && cap > 0, "Invalid arguments to auth_login()");
    SB body = request_body(name, "password", password, registering);
    Json answer;
    char code[32];
    const AuthResult result = request(server, "login", &body, &answer, message, cap, code);
    body_free(&body);
    // Creating an account whose name exists checks the owner's password:
    // for anyone else that name is simply taken.
    if (result == AUTH_REFUSED && registering && !strcmp(code, "wrong_password"))
        snprintf(message, cap, "This nickname is already taken, choose another one");
    if (result != AUTH_OK)
        return result;

    // The server may spell the name differently, but it must be the same name.
    const SV canonical = json_get_string(&answer.root, "name", "");
    const SV token = json_get_string(&answer.root, "token", "");
    const bool ok = valid_name(canonical) && same_name_ignoring_case(canonical, name) && auth_valid_token(token) &&
                    strlen(server) < sizeof(out->server);
    if (ok)
    {
        *out = (Account){0};
        copy_printable(out->name, sizeof(out->name), canonical);
        copy_printable(out->token, sizeof(out->token), token);
        snprintf(out->server, sizeof(out->server), "%s", server);
        if (json_get_bool(&answer.root, "created", 0))
            fds_log(FINFO, "Registered the account %s", out->name);
        fds_log(FINFO, "Signed in as %s", out->name);
    }
    else
    {
        fds_log(FWARN, "The account server sent an invalid session");
        snprintf(message, cap, UNREACHABLE_TEXT);
    }
    auth_wipe(answer.arena.data, answer.arena.offset);
    json_free(&answer);
    return ok ? AUTH_OK : AUTH_UNREACHABLE;
}

AuthResult auth_check(const Account *account, char *message, usize cap)
{
    FDS_ASSERT(account && account->name[0] && account->token[0] && account->server[0] && message && cap > 0,
               "Invalid arguments to auth_check()");
    SB body = request_body(account->name, "token", account->token, false);
    Json answer;
    char code[32];
    const AuthResult result = request(account->server, "check", &body, &answer, message, cap, code);
    body_free(&body);
    if (result == AUTH_OK)
        json_free(&answer);
    return result;
}

// Logout
// ================================================================================================================

typedef struct
{
    FdsThread thread;
    bool started; // thread exists and has not been joined
    Account account;
} Logout;

static Logout logout;

static s32 logout_thread(void *arg)
{
    fds_unused(arg);
    char message[256];
    Json answer;
    if (!fds_http_init())
        fds_log(FWARN, "Could not start the network library, the session stays open until it expires");
    else
    {
        SB body = request_body(logout.account.name, "token", logout.account.token, false);
        char code[32];
        if (request(logout.account.server, "logout", &body, &answer, message, sizeof(message), code) == AUTH_OK)
        {
            json_free(&answer);
            fds_log(FINFO, "Signed %s out", logout.account.name);
        }
        else
            fds_log(FWARN, "Could not sign out on the server: %s", message);
        body_free(&body);
    }
    auth_wipe(&logout.account, sizeof(logout.account));
    return 0;
}

void auth_logout_start(const Account *account)
{
    FDS_ASSERT(account && account->name[0] && account->token[0] && account->server[0],
               "Invalid arguments to auth_logout_start()");
    // Signing out twice takes signing in again in between, so a previous
    // logout has long finished by now and this does not wait.
    auth_shutdown();
    logout.account = *account;
    logout.started = fds_thread_create(&logout.thread, logout_thread, NULL);
    if (!logout.started)
    {
        fds_log(FWARN, "Could not start signing out, the session stays open until it expires");
        auth_wipe(&logout.account, sizeof(logout.account));
    }
}

void auth_shutdown(void)
{
    if (!logout.started)
        return;
    fds_thread_join(&logout.thread, NULL);
    logout.started = false;
}

// Game handoff
// ================================================================================================================

bool auth_handoff(const char *game_dir, const Account *account, const char *server)
{
    FDS_ASSERT(game_dir && server, "Invalid arguments to auth_handoff()");
    char path[PATH_CAP];
    if (!files_join(path, sizeof(path), game_dir, AUTH_HANDOFF))
        return false;
    const bool signed_in = account && account->name[0] && account->token[0];
    if (!signed_in && !server[0])
    {
        if (fds_file_exists(path) != 0)
            return true;
        if (fds_file_delete(path) != 0)
        {
            fds_log(FERROR, "Could not remove the old session in %s", path);
            return false;
        }
        return true;
    }

    char text[NICK_LIMIT + AUTH_TOKEN_SIZE + AUTH_SERVER_CAP + 32];
    const s32 n = snprintf(text, sizeof(text), "name=%s\ntoken=%s\nserver=%s\n", signed_in ? account->name : "",
                           signed_in ? account->token : "", server);
    FDS_ASSERT(n > 0 && (usize)n < sizeof(text), "The session does not fit the handoff file");
    const bool ok = fds_dir_create_parents(path) == 0 && platform_write_private_file(path, text, (usize)n);
    auth_wipe(text, sizeof(text));
    if (!ok)
        fds_log(FERROR, "Could not write the session to %s", path);
    return ok;
}
