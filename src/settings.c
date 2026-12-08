#include "settings.h"
#include <stdlib.h>
#include <string.h>

static bool settings_path(char *out, usize cap)
{
    char dir[PATH_CAP];
    if (!platform_config_dir(dir, sizeof(dir)))
        return false;
    s32 n = snprintf(out, cap, "%s/settings.cfg", dir);
    return n > 0 && (usize)n < cap;
}

static bool valid_nickname(const char *nick)
{
    usize len = strlen(nick);
    if (len > NICK_LIMIT)
        return false;
    for (usize i = 0; i < len; i++)
    {
        char c = nick[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    }
    return true;
}

static void apply(App *a, const char *key, const char *value)
{
    if (!strcmp(key, "nickname"))
    {
        if (valid_nickname(value))
            snprintf(a->nickname, sizeof(a->nickname), "%s", value);
    }
    else if (!strcmp(key, "ram"))
    {
        s32 ram = (s32)strtol(value, NULL, 10);
        if (ram >= RAM_MIN && ram <= RAM_MAX && (ram - RAM_MIN) % RAM_STEP == 0)
            a->ram = ram;
    }
    else if (!strcmp(key, "build"))
    {
        for (usize i = 0; i < BUILD_COUNT; i++)
            if (!strcmp(builds[i].id, value))
                a->selected = i;
    }
    else if (!strcmp(key, "install_dir"))
    {
        char dir[PATH_CAP];
        if (platform_normalize_dir(value, dir, sizeof(dir)))
            memcpy(a->install_dir, dir, sizeof(dir));
    }
}

void settings_load(App *a)
{
    char path[PATH_CAP];
    if (!settings_path(path, sizeof(path)) || !FileExists(path))
        return;
    char *text = LoadFileText(path);
    if (!text)
        return;

    for (char *line = text; line && *line;)
    {
        char *next = strchr(line, '\n');
        if (next)
            *next++ = '\0';
        usize len = strlen(line);
        if (len > 0 && line[len - 1] == '\r')
            line[len - 1] = '\0';
        char *eq = strchr(line, '=');
        if (eq)
        {
            *eq = '\0';
            apply(a, line, eq + 1);
        }
        line = next;
    }
    UnloadFileText(text);
}

bool settings_save(const App *a)
{
    char path[PATH_CAP];
    if (!settings_path(path, sizeof(path)))
    {
        fds_log(FERROR, "No folder to save settings in");
        return false;
    }
    SB text = sb_new();
    sb_appendf(&text, "nickname=%s\n", a->nickname);
    sb_appendf(&text, "ram=%d\n", a->ram);
    sb_appendf(&text, "build=%s\n", builds[a->selected].id);
    sb_appendf(&text, "install_dir=%s\n", a->install_dir);
    bool ok = fds_file_write_sb(path, &text) == 0;
    sb_free(&text);
    if (!ok)
        fds_log(FERROR, "Could not save settings to %s", path);
    return ok;
}
