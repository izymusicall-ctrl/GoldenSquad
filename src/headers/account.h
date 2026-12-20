#ifndef GS_ACCOUNT_H
#define GS_ACCOUNT_H
#include "app.h"

// The account window and the saved session: the launcher's side of signing
// in. The window only gets a session (signin.h asks the server in the
// background); Play starts the game with it later (play.h).

// Opens the window on the sign-in or the create-account tab, showing `error`
// (the server's answer to the last try) or no message when it is NULL.
void account_open(App *app, bool registering, const char *error);
// Closes the window without signing in: a password typed but not sent is
// wiped, and the nickname goes back to the one that is signed in.
void account_close(App *app);
// Switches between the sign-in and the create-account tab.
void account_show_tab(App *app, bool registering);
// The window's button: checks what can be checked here, then asks the server.
void account_submit(App *app);
// Call every frame: takes the server's answer once it is there.
void account_poll(App *app);

// Keeps `session`, which the server has just confirmed, and closes the window.
void account_accept(App *app, const Account *session);
// The server no longer accepts the saved session, or the build needs one:
// forgets it and asks to sign in again, showing `reason`.
void account_expired(App *app, const char *reason);
// Ends the saved session; the server revokes it in the background.
void account_sign_out(App *app);
#endif
