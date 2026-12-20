#ifndef GS_GAME_H
#define GS_GAME_H
#include "app.h"

// What a start found out about the player's account, for the launcher to
// remember. Only builds whose server has accounts report anything.
typedef enum
{
    GAME_ACCOUNT_NONE,
    GAME_ACCOUNT_SIGNED_IN,     // `account` is the session the game runs with
    GAME_ACCOUNT_NEED_PASSWORD, // no session the server accepts: sign in first (signin.h)
} GameAccountEvent;

typedef struct
{
    GameAccountEvent event;
    Account account;
} GameAccount;

// Play, on a background thread: check the saved session when the build's
// server has accounts (auth.h), bring the build's pack up to date (pack.h),
// install whatever Minecraft, Java and NeoForge files are missing
// (minecraft.h), start the game and wait until it closes. The build lives in
// <root>/<build id>. `account` is the saved session for `player`, or NULL.
// Does nothing while a previous start or game is running.
void game_start(const char *pack_url, const char *root, const char *build_id, const char *player,
                const Account *account, s32 ram_mb);
// Moves what Play installed under `from` (Minecraft, Java and every build) to
// `to`, so a new install folder starts with everything already downloaded. A
// folder `to` already has stays where it was. When one cannot be moved (`to`
// is on another disk) the ones already moved go back and it returns false.
// Call only while no game is being started or played.
bool game_move_install(const char *from, const char *to);
// Copies the progress for the UI, and hands out what the start learned about
// the account once (GAME_ACCOUNT_NONE otherwise). A failure and its account
// reason always arrive in the same call. Cheap enough to call every frame.
void game_poll(TaskStatus *out, GameAccount *account);
// Stops a start in progress and waits for it; a running game keeps running.
// Files are only ever moved into place once complete, so nothing is left half
// written.
void game_shutdown(void);
#endif
