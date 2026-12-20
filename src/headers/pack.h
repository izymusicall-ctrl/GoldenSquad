#ifndef GS_PACK_H
#define GS_PACK_H
#include "task.h"

// A build's files are published as a pack: pack.json lists every file with
// its size and SHA-1, and the files sit in minecraft/ beside it (see the
// GoldenSquad-TMR repository). Installing a pack makes a game folder match it:
//
// - missing files are downloaded, and every download is checked by SHA-1;
// - folders named in "mirror" (mods, kubejs) match the pack exactly: changed
//   files are replaced and files the pack does not ship are deleted;
// - other files (configs) are replaced only when the pack changes them, so a
//   player's own settings survive;
// - files removed from the pack are deleted; nothing else is ever touched.
//
// What was installed last is kept in <game folder>/.goldensquad/pack.json.

// What the pack runs on, from its pack.json.
typedef struct
{
    char minecraft[32]; // "1.21.1"
    char neoforge[32];  // "21.1.268"
    // Base URL of the server's account API without a trailing slash (auth.h),
    // empty when players need no account.
    char auth[AUTH_SERVER_CAP];
    // Without `auth`: the UDP port to find the server on the local network
    // with (lan.h), or 0.
    u16 discover;
} PackInfo;

// Downloads only the pack.json at `url` and reads what it runs on and its
// account server. Blocking; reports through `task`.
bool pack_info(const char *url, PackInfo *info, Task *task);
// Brings `game_dir` up to date with the pack at `url`. Runs on a worker
// thread and reports through `task`.
bool pack_install(const char *url, const char *game_dir, PackInfo *info, Task *task);
#endif
