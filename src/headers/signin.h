#ifndef GS_SIGNIN_H
#define GS_SIGNIN_H
#include "app.h"

// The account window's Sign in and Create account, on a background thread:
// reads the build's pack.json for its account server (pack.h), finds it on
// the local network when the pack says so (lan.h) and signs in,
// or creates the account first (auth.h). It only gets a session; Play starts
// the game with it later.

typedef struct
{
    TaskState state; // TASK_RUNNING, then TASK_DONE or TASK_FAILED
    char error[256]; // for the player, when it failed
    Account account; // the session, when it is done
} SignIn;

// Does nothing while a previous sign-in is still running. The password is
// copied and wiped as soon as it was sent.
void signin_start(const char *pack_url, const char *name, const char *password, bool registering);
// Copies the outcome. A finished sign-in is handed out once; after that, and
// before any start, the state is TASK_IDLE.
void signin_poll(SignIn *out);
// Waits for a sign-in still in progress.
void signin_shutdown(void);
#endif
