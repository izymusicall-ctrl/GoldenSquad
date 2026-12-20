#ifndef GS_AUTH_H
#define GS_AUTH_H
#include "app.h"

// Accounts on a build's server. A build whose pack.json names an "auth"
// server lets only registered players in: the launcher signs in over the
// server's HTTP API and hands the session token to the game, whose mod logs
// the player in with it. All requests block: call them from a worker thread.
//
//   POST <server>/api/login   {"name", "password", "register": bool}
//                             -> {"ok": true, "name", "token", "created"}
//   POST <server>/api/check   {"name", "token"} -> {"ok": true}
//   POST <server>/api/logout  {"name", "token"} -> {"ok": true}
//
// A refusal comes as HTTP 4xx with {"ok": false, "error", "message"}, where
// "message" is written for the player.

typedef enum
{
    AUTH_OK,
    AUTH_REFUSED,     // the server said no; the message is the server's own
    AUTH_UNREACHABLE, // no answer, or one that makes no sense
} AuthResult;

// Signs `name` in with `password`. With `registering` the account is created
// first; when it exists already, its owner (the right password) is simply
// signed in and anyone else is told the name is taken. On AUTH_OK `out`
// holds the session, with the name as the server spells it. Otherwise
// `message` says why, for the player.
AuthResult auth_login(const char *server, const char *name, const char *password, bool registering, Account *out,
                      char *message, usize cap);
// Whether the server still accepts the saved session.
AuthResult auth_check(const Account *account, char *message, usize cap);

// Ends the session on its server, on a thread of its own, so the token is no
// longer good even if a copy of it survives somewhere. Best effort: an
// unreachable server only means the token expires on its own.
void auth_logout_start(const Account *account);
// Waits for a logout still in progress.
void auth_shutdown(void);

// Whether `token` has the shape of a session token: 64 hexadecimal digits.
bool auth_valid_token(SV token);

// Gives the game its session: <game_dir>/.goldensquad/auth.txt holds
// "name=<nick>" and "token=<token>" lines and only the player can read it,
// plus "server=<host:port>" when `server` is not empty: the server found on
// the local network (lan.h), which the game's "Join the server" goes to.
// With neither (`account` NULL or empty) the file is removed, so the game
// never picks up an old one.
bool auth_handoff(const char *game_dir, const Account *account, const char *server);

// Overwrites secrets, in a way the compiler does not skip as a dead store.
void auth_wipe(void *data, usize size);
#endif
