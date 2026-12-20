#ifndef GS_STATUS_H
#define GS_STATUS_H
#include "app.h"

// What the launcher tells the player, worked out from its state. The views
// (ui/views.c) only put these texts on screen: they decide nothing.

typedef enum
{
    TONE_HINT,    // how to use what is on screen
    TONE_BUSY,    // work in progress
    TONE_PROBLEM, // something the player has to deal with
} StatusTone;

typedef struct
{
    const char *text;
    StatusTone tone;
} StatusLine;

// The name in the top bar: the account's, or the one typed for the next
// sign-in. Empty when there is none yet.
const char *status_player(const App *app);
// How the update check went, for the top bar; empty when there is nothing to say.
const char *status_update_check(const App *app);
// The line under the settings window's fields, and under the account window's.
StatusLine status_settings(const App *app);
StatusLine status_account(const App *app);

// The Play button and the line above it.
typedef struct
{
    const char *title; // "Play", or "Preparing" while `busy`
    char detail[96];   // the build, and how far the download is
    char line[336];    // what is going on, or what went wrong
    bool busy, problem;
} PlayStatus;
void status_play(const App *app, PlayStatus *out);

// The update window.
typedef struct
{
    s32 step;          // 0 download, 1 unpack, 2 install, 3 restart
    const char *stage; // "Downloading"
    char detail[96];   // "12.0 MB / 30.5 MB"
    const char *item;  // the file being worked on
    f32 progress;      // 0 .. 1
    bool unmeasured;   // the step has no length to show
    bool failed;
} UpdateProgress;
void status_updating(const App *app, UpdateProgress *out);

// What the splash says `shown` seconds after it appeared.
void status_startup(const App *app, f32 shown, char *out, usize cap);
#endif
