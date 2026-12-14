#ifndef GS_MINECRAFT_H
#define GS_MINECRAFT_H
#include "task.h"

// Installs and starts Minecraft with NeoForge, the way Mojang's own launcher
// does, from Mojang's and NeoForge's servers:
//
//   <root>/runtime/     Java, the build Mojang ships for each Minecraft version
//   <root>/minecraft/   versions/, libraries/ and assets/, shared by every build
//   <game_dir>/         the build's mods, configs, saves and options
//
// Players are offline accounts: the nickname is the identity, as on the
// GoldenSquad servers.
typedef struct
{
    const char *root;      // install folder
    const char *game_dir;  // the build's own folder
    const char *minecraft; // "1.21.1"
    const char *neoforge;  // "21.1.268"
    const char *player;    // nickname
    s32 ram_mb;
} GameSetup;

// Downloads whatever is missing: Minecraft, Java, then NeoForge, whose
// installer runs once per NeoForge version. Runs on a worker thread.
bool minecraft_install(const GameSetup *setup, Task *task);
// Starts the game as a separate process, which `game` then follows; its
// output goes to <game_dir>/logs/launcher-output.log.
bool minecraft_launch(const GameSetup *setup, PlatformProcess *game, Task *task);
#endif
