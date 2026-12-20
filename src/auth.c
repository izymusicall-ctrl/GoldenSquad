#include "auth.h"
#include "files.h"
#include "fds_ext_http.h"
#include "FdsJson/fds_json.h"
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

    while (size--)
        *bytes++ = 0;
}

void account_init(Account *account)
{
    FDS_ASSERT(account, "Invalid arguments to account_init()");
    auth_wipe(account->name_data, sizeof(account->name_data));
    auth_wipe(account->token_data, sizeof(account->token_data));
    auth_wipe(account->server_data, sizeof(account->server_data));
    account->name = STRBUF_ARRAY(account->name_data);
    account->token = STRBUF_ARRAY(account->token_data);
    account->server = STRBUF_ARRAY(account->server_data);
}

void account_clear(Account *account)
{
    FDS_ASSERT(account, "Invalid arguments to account_clear()");
    FDS_ASSERT(strbuf_is_valid(&account->name) && strbuf_is_valid(&account->token) &&
                   strbuf_is_valid(&account->server),
               "Account must be initialized before it is cleared");
    auth_wipe(account->name_data, sizeof(account->name_data));
    auth_wipe(account->token_data, sizeof(account->token_data));
    auth_wipe(account->server_data, sizeof(account->server_data));
    strbuf_clear(&account->name);
    strbuf_clear(&account->token);
    strbuf_clear(&account->server);
}

bool account_copy(Account *dst, const Account *src)
{
    FDS_ASSERT(dst && src, "Invalid arguments to account_copy()");
    if (dst == src)
        return true;
    FDS_ASSERT(strbuf_is_valid(&src->name) && strbuf_is_valid(&src->token) &&
                   strbuf_is_valid(&src->server),
               "Source account must be initialized before it is copied");
    account_init(dst);
    if (!strbuf_set_sv(&dst->name, strbuf_to_sv(&src->name)) ||
        !strbuf_set_sv(&dst->token, strbuf_to_sv(&src->token)) ||
        !strbuf_set_sv(&dst->server, strbuf_to_sv(&src->server)))
    {
        account_clear(dst);
        return false;
    }
    return true;
}

static void copy_sv(char *dst, usize cap, SV sv)
{
    usize n = sv.count < cap - 1 ? sv.count : cap - 1;
    memcpy(dst, sv.data, n);
    dst[n] = '\0';
}

// Requests
// ================================================================================================================

// {"name": name, <key>: secret}, plus "register": true for a login. The JSON
// arena holds a copy of the secret, so it is wiped before it is freed.
static SB request_body(const char *name, const char *key, const char *secret, bool registering)
{
    FdsJson doc = fds_json_new_cap(4 * KB);
    doc.root = fds_json_object();
    fds_json_object_put(&doc, &doc.root, "name", fds_json_string(&doc, name));
    fds_json_object_put(&doc, &doc.root, key, fds_json_string(&doc, secret));
    if (registering)
        fds_json_object_put(&doc, &doc.root, "register", fds_json_bool(true));
    SB body = fds_json_stringify(&doc.root);
    //TODO: 
    //Because FdsJson now use GrowingArena usinh auth_wipe may couse some problems
    //auth_wipe(doc.arena.data, doc.arena.offset);
    fds_json_free(&doc);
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
static AuthResult request(const char *server, const char *endpoint, const SB *body, FdsJson *answer, char *message,
                          usize cap, char code_out[32])
{
    code_out[0] = '\0';
    char url[AUTH_SERVER_CAP + 32];
    const s32 n = snprintf(url, sizeof(url), "%s/api/%s", server, endpoint);
    fds_log(FDEBUG, "Sending account request: %s", endpoint);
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
    FdsHttpOptions options = fds_http_options_default();
    options.user_agent = "GoldenSquad-Launcher";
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
        fds_log(FWARN, "%s: %s", url, response.error[0] ? response.error : fds_http_result_string(response.result));
        fds_free(data);
        snprintf(message, cap, UNREACHABLE_TEXT);
        return AUTH_UNREACHABLE;
    }

    *answer = fds_json_parse_sv((SV){.count = size, .data = data});
    fds_free(data);
    if (!answer->ok || !fds_json_is(&answer->root, FDS_JSON_OBJECT))
    {
        // A proxy's error page, or a server that is not the account API.
        fds_log(FWARN, "%s answered HTTP %ld without valid JSON", url, response.http_status);
        fds_json_free(answer);
        snprintf(message, cap, UNREACHABLE_TEXT);
        return AUTH_UNREACHABLE;
    }
    if (response.result == FDS_HTTP_OK && fds_json_get_bool(&answer->root, "ok", 0))
        return AUTH_OK;

    const SV text = fds_json_get_string(&answer->root, "message", "");
    const SV code = fds_json_get_string(&answer->root, "error", "");
    fds_log(FINFO, "%s refused: HTTP %ld, %.*s", url, response.http_status, (s32)code.count, code.data);
    copy_sv(code_out, 32, code);
    if (text.count > 0)
        copy_sv(message, cap, text);
    else
        snprintf(message, cap, "The account server refused (%.*s)", (s32)code.count, code.data);
    fds_json_free(answer);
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

static bool valid_token(SV token)
{
    if (token.count != AUTH_TOKEN_SIZE - 1)
        return false;
    for (usize i = 0; i < token.count; i++)
    {
        const char c = token.data[i];
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')))
            return false;
    }
    return true;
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
    FDS_ASSERT(strbuf_is_valid(&out->name) && strbuf_is_valid(&out->token) && strbuf_is_valid(&out->server),
               "Output account must be initialized before auth_login()");
    SB body = request_body(name, "password", password, registering);
    FdsJson answer;
    char code[32];
    const AuthResult result = request(server, "login", &body, &answer, message, cap, code);
    body_free(&body);
    // Creating an account whose name exists checks the owner's password:
    // for anyone else that name is simply taken.
    if (result == AUTH_REFUSED && registering && !strcmp(code, "wrong_password"))
        snprintf(message, cap, "This nickname is already taken, choose another one");
    if (result != AUTH_OK)
        return result;
    fds_log(FDEBUG, "Account server accepted sign-in");
    // The server may spell the name differently, but it must be the same name.
    const SV canonical = fds_json_get_string(&answer.root, "name", "");
    const SV token = fds_json_get_string(&answer.root, "token", "");
    const bool ok = valid_name(canonical) && same_name_ignoring_case(canonical, name) && valid_token(token) &&
                    strlen(server) < sizeof(out->server_data);
    if (ok)
    {
        account_clear(out);
        const bool stored = strbuf_set_sv(&out->name, canonical) && strbuf_set_sv(&out->token, token) &&
                            strbuf_set(&out->server, server);
        FDS_ASSERT(stored, "Validated account data must fit its storage");
        if (fds_json_get_bool(&answer.root, "created", 0))
            fds_log(FINFO, "Registered the account %s", strbuf_cstr(&out->name));
        fds_log(FINFO, "Signed in as %s", strbuf_cstr(&out->name));
    }
    else
    {
        fds_log(FWARN, "The account server sent an invalid session");
        snprintf(message, cap, UNREACHABLE_TEXT);
    }
    //TODO: refactor this out
    // auth_wipe(answer.arena.data, answer.arena.offset);
    fds_json_free(&answer);
    return ok ? AUTH_OK : AUTH_UNREACHABLE;
}

AuthResult auth_check(const Account *account, char *message, usize cap)
{
    FDS_ASSERT(account && strbuf_is_valid(&account->name) && strbuf_is_valid(&account->token) &&
                   strbuf_is_valid(&account->server) && account->name.count && account->token.count &&
                   account->server.count && message && cap > 0,
               "Invalid arguments to auth_check()");
    SB body = request_body(strbuf_cstr(&account->name), "token", strbuf_cstr(&account->token), false);
    FdsJson answer;
    char code[32];
    const AuthResult result = request(strbuf_cstr(&account->server), "check", &body, &answer, message, cap, code);
    body_free(&body);
    if (result == AUTH_OK)
        fds_json_free(&answer);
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
    FdsJson answer;
    if (!fds_http_init())
        fds_log(FWARN, "Could not start the network library, the session stays open until it expires");
    else
    {
        SB body = request_body(strbuf_cstr(&logout.account.name), "token",
                               strbuf_cstr(&logout.account.token), false);
        char code[32];
        if (request(strbuf_cstr(&logout.account.server), "logout", &body, &answer, message, sizeof(message),
                    code) == AUTH_OK)
        {
            fds_json_free(&answer);
            fds_log(FINFO, "Signed %s out", strbuf_cstr(&logout.account.name));
        }
        else
            fds_log(FWARN, "Could not sign out on the server: %s", message);
        body_free(&body);
    }
    account_clear(&logout.account);
    return 0;
}

void auth_logout_start(const Account *account)
{
    FDS_ASSERT(account && strbuf_is_valid(&account->name) && strbuf_is_valid(&account->token) &&
                   strbuf_is_valid(&account->server) && account->name.count && account->token.count &&
                   account->server.count,
               "Invalid arguments to auth_logout_start()");
    // Signing out twice takes signing in again in between, so a previous
    // logout has long finished by now and this does not wait.
    auth_shutdown();
    account_init(&logout.account);
    FDS_ASSERT(account_copy(&logout.account, account), "Could not copy account for logout");
    logout.started = fds_thread_create(&logout.thread, logout_thread, NULL);
    if (!logout.started)
    {
        fds_log(FWARN, "Could not start signing out, the session stays open until it expires");
        account_clear(&logout.account);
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

bool auth_handoff(const char *game_dir, const Account *account)
{
    FDS_ASSERT(game_dir, "Invalid arguments to auth_handoff()");
    char path[PATH_CAP];
    if (!files_join(path, sizeof(path), game_dir, AUTH_HANDOFF))
        return false;
    if (!account || !strbuf_is_valid(&account->name) || !strbuf_is_valid(&account->token) ||
        account->name.count == 0 || account->token.count == 0)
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

    char text[NICK_LIMIT + AUTH_TOKEN_SIZE + 16];
    const s32 n = snprintf(text, sizeof(text), "name=%s\ntoken=%s\n", strbuf_cstr(&account->name),
                           strbuf_cstr(&account->token));
    FDS_ASSERT(n > 0 && (usize)n < sizeof(text), "The session does not fit the handoff file");
    const bool ok = fds_dir_create_parents(path) == 0 && platform_write_private_file(path, text, (usize)n);
    auth_wipe(text, sizeof(text));
    if (!ok)
        fds_log(FERROR, "Could not write the session to %s", path);
    return ok;
}
