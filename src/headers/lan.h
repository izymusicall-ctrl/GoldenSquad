#ifndef GS_LAN_H
#define GS_LAN_H
#include "app.h"
#include "pack.h"
#include "task.h"

// Finding the build's server on the local network, for builds whose pack.json
// says "discover": <port> instead of a fixed "auth" URL. The launcher
// broadcasts LAN_PROBE to that UDP port; the server's mod (GSOptimizations)
// answers from the computer it runs on with
//   {"goldensquad": 1, "name": "...", "game": 25565, "api": 25566}
// so the server can run on any computer of the network.

#define LAN_PROBE "GOLDENSQUAD_DISCOVER 1"
#define LAN_ADDRESS_CAP 64

typedef struct
{
    char auth[AUTH_SERVER_CAP];  // "http://192.168.0.12:25566", see auth.h
    char game[LAN_ADDRESS_CAP];  // "192.168.0.12:25565", for the game to join
} ServerAddress;

// Where the build's account API and game server are: the fixed "auth" of the
// pack (and no game address: the game keeps its own), or what answered on
// the local network. Blocking, at most a few seconds. False when the build
// has no accounts (with `task` untouched) or, with a failed `task`, when
// nothing answered.
bool lan_server_address(const PackInfo *info, ServerAddress *out, Task *task);
#endif
