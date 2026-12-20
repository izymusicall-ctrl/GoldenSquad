#include "settings.h"
#include "auth.h"
#include "files.h"
#include "platforms/platform.h"
#include <string.h>

static char *settings_ini_path(void)
{
    FdsPath config_dir zeroe;
    if (!fds_path_user_config_dir(&config_dir))
        return NULL;

    if (!fds_path_push(&config_dir, "GoldenSquad") ||
        !fds_path_push(&config_dir, "settings.ini"))
    {
        fds_path_free(&config_dir);
        return NULL;
    }

    char *path = fds_path_format(&config_dir, FDS_PATH_NATIVE);
    fds_path_free(&config_dir);
    return path;
}

bool settings_default_install_dir(FdsPath *out)
{
    FDS_ASSERT(out, "Invalid arguments to settings_default_install_dir()");
    char dir[PATH_CAP];
    if (!platform_data_dir(dir, sizeof(dir)) || fds_path_parse(out, dir, FDS_PATH_NATIVE) != FDS_PATH_OK)
    {
        fds_path_free(out);
        return false;
    }
    fds_path_normalize(out);
    return true;
}

static bool valid_nickname(SV nick)
{
    if (nick.count > NICK_LIMIT)
        return false;
    for (usize i = 0; i < nick.count; i++)
    {
        char c = nick.data[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    }
    return true;
}

// The session from the last sign-in. All three parts or none: a token is only
// good for its own name on its own server.
static void load_account(const IniConfig *ini, Account *out)
{
    SV name = ini_get(ini, "Account", "name");
    SV token = ini_get(ini, "Account", "token");
    SV server = ini_get(ini, "Account", "server");
    if (name.count == 0 || !valid_nickname(name) || !auth_valid_token(token) || server.count == 0 ||
        server.count >= sizeof(out->server))
        return;
    *out = (Account){0};
    memcpy(out->name, name.data, name.count);
    memcpy(out->token, token.data, token.count);
    memcpy(out->server, server.data, server.count);
}

void settings_load(App *a)
{
    char *config_file = settings_ini_path();
    if (!config_file || fds_file_exists(config_file) != 0)
    {
        fds_free(config_file);
        return;
    }

    IniConfig ini = ini_parse(config_file);
    fds_free(config_file);

    SV nickname = ini_get(&ini, "User", "nickname");
    if (nickname.count > 0 && valid_nickname(nickname))
    {
        sb_free(&a->nickname);
        a->nickname = sv_to_sb(nickname);
    }

    s32 ram = ini_get_int(&ini, "User", "ram", a->ram);
    if (ram >= RAM_MIN && ram <= RAM_MAX && (ram - RAM_MIN) % RAM_STEP == 0)
        a->ram = ram;

    SV build = ini_get(&ini, "User", "build");
    if (build.count > 0)
    {
        for (usize i = 0; i < BUILD_COUNT; i++)
        {
            if (sv_eq_cstr(build, builds[i].id))
            {
                a->selected = i;
                break;
            }
        }
    }

    SV install_dir = ini_get(&ini, "User", "install_dir");
    if (install_dir.count > 0)
    {
        char *dir_str = sv_to_cstr(install_dir);
        FdsPath parsed zeroe;
        if (fds_path_parse(&parsed, dir_str, FDS_PATH_NATIVE) == FDS_PATH_OK &&
            fds_path_validate(&parsed, FDS_PATH_NATIVE) == FDS_PATH_OK &&
            fds_path_is_absolute(&parsed, FDS_PATH_NATIVE))
        {
            fds_path_normalize(&parsed);
            fds_path_free(&a->install_dir);
            a->install_dir = parsed;
        }
        else
        {
            fds_path_free(&parsed);
        }
        fds_free(dir_str);
    }

    load_account(&ini, &a->account);
    ini_free(&ini);
}

// Closes the folder that holds `file` to everyone but the player.
static void make_folder_private(const char *file)
{
    const char *name = files_name(file);
    char folder[PATH_CAP];
    // Without the separator in front of the name.
    if (name > file && sv_copy_to_buf(sv_from_parts(file, (usize)(name - file) - 1), folder, sizeof(folder)))
        platform_make_private_folder(folder);
}

bool settings_save(const App *a)
{
    char *config_file = settings_ini_path();
    if (!config_file)
    {
        fds_log(FERROR, "No folder to save settings in");
        return false;
    }

    if (fds_dir_create_parents(config_file) != 0)
    {
        fds_log(FERROR, "Could not create settings directory for %s", config_file);
        fds_free(config_file);
        return false;
    }
    // The file keeps the session token: only the player may look inside.
    make_folder_private(config_file);

    IniConfig ini = (fds_file_exists(config_file) == 0)
                        ? ini_parse(config_file)
                        : (IniConfig)zero;

    const char *nick = (a->nickname.items && a->nickname.count > 0) ? a->nickname.items : "";
    ini_set(&ini, "User", "nickname", nick);
    ini_set_int(&ini, "User", "ram", a->ram);

    const char *build_id = (a->selected < BUILD_COUNT) ? builds[a->selected].id : builds[0].id;
    ini_set(&ini, "User", "build", build_id);

    char *install_str = fds_path_format(&a->install_dir, FDS_PATH_NATIVE);
    if (!install_str || !fds_path_is_absolute(&a->install_dir, FDS_PATH_NATIVE) ||
        fds_path_validate(&a->install_dir, FDS_PATH_NATIVE) != FDS_PATH_OK)
    {
        fds_log(FERROR, "Invalid install directory, settings were not saved");
        fds_free(install_str);
        ini_free(&ini);
        fds_free(config_file);
        return false;
    }
    ini_set(&ini, "User", "install_dir", install_str);
    fds_free(install_str);

    // Never the password: the token stands in for it until the player signs out.
    if (a->account.name[0])
    {
        ini_set(&ini, "Account", "name", a->account.name);
        ini_set(&ini, "Account", "token", a->account.token);
        ini_set(&ini, "Account", "server", a->account.server);
    }
    else
    {
        ini_remove(&ini, "Account", "name");
        ini_remove(&ini, "Account", "token");
        ini_remove(&ini, "Account", "server");
    }

    bool ok = ini_save(&ini, config_file);
    if (!ok)
        fds_log(FERROR, "Could not save settings to %s", config_file);

    ini_free(&ini);
    fds_free(config_file);
    return ok;
}