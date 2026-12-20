#include "lan.h"
#include "json/json.h"
#include "platforms/platform.h"
#include <stdio.h>
#include <string.h>

#define LAN_TRIES 3
#define LAN_WAIT_MS 700

// Reads the server's answer: its ports, on the computer `host` it came from.
static bool parse_answer(const char *reply, const char *host, ServerAddress *out)
{
    Json doc = json_parse_cstr(reply);
    if (!doc.ok)
        return false;
    const f64 marker = json_get_number(&doc.root, "goldensquad", 0);
    const f64 game = json_get_number(&doc.root, "game", 0);
    const f64 api = json_get_number(&doc.root, "api", 0);
    json_free(&doc);
    if (marker != 1 || game < 1 || game > 65535 || api < 1 || api > 65535 || game != (s32)game || api != (s32)api)
        return false;
    snprintf(out->auth, sizeof(out->auth), "http://%s:%d", host, (s32)api);
    snprintf(out->game, sizeof(out->game), "%s:%d", host, (s32)game);
    return true;
}

bool lan_server_address(const PackInfo *info, ServerAddress *out, Task *task)
{
    FDS_ASSERT(info && out && task, "Invalid arguments to lan_server_address()");
    *out = (ServerAddress){0};
    if (info->auth[0])
    {
        snprintf(out->auth, sizeof(out->auth), "%s", info->auth);
        return true;
    }
    if (!info->discover)
        return false;

    task_stage(task, "Looking for the server on your network", 0, false);
    // Datagrams can get lost on Wi-Fi, so the question goes out a few times.
    for (s32 i = 0; i < LAN_TRIES; i++)
    {
        char reply[512], host[16];
        if (platform_lan_query(info->discover, LAN_PROBE, LAN_WAIT_MS, reply, sizeof(reply), host) &&
            parse_answer(reply, host, out))
        {
            fds_log(FINFO, "Found the server on the local network: game %s, accounts %s", out->game, out->auth);
            return true;
        }
    }
    task_fail(task, "No GoldenSquad server answered on your local network. Make sure it is running and its "
                    "firewall lets in UDP and TCP port %d and TCP port 25565.",
              (s32)info->discover);
    return false;
}
