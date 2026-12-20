#include "settings_window.h"
#include "folder_picker.h"
#include "game.h"
#include "settings.h"
#include <math.h>

static const char INVALID_PATH[] = "Enter a valid absolute path";

static bool parse_install_path(const char *text, FdsPath *path)
{
    FDS_ASSERT(text && path, "Invalid arguments to parse_install_path()");
    if (fds_path_parse(path, text, FDS_PATH_NATIVE) != FDS_PATH_OK ||
        fds_path_validate(path, FDS_PATH_NATIVE) != FDS_PATH_OK || !fds_path_is_absolute(path, FDS_PATH_NATIVE))
    {
        fds_path_free(path);
        return false;
    }
    fds_path_normalize(path);
    return true;
}

// Makes `path` the draft folder and the text of its field.
static bool set_draft_path(App *a, const FdsPath *path)
{
    FdsPath copy zeroe;
    char *text = fds_path_format(path, FDS_PATH_NATIVE);
    if (!text || !fds_path_copy(&copy, path))
    {
        fds_free(text);
        return false;
    }
    fds_path_free(&a->draft_dir);
    a->draft_dir = copy;
    sb_free(&a->draft_path_text);
    a->draft_path_text = sb_from_cstr(text);
    fds_free(text);
    return true;
}

// Parses `text` into the draft; `error` is shown when it is not a folder path.
static void set_draft_text(App *a, const char *text, const char *error)
{
    FdsPath path zeroe;
    if (!parse_install_path(text, &path))
    {
        a->settings_error = error;
        return;
    }
    if (!set_draft_path(a, &path))
        a->settings_error = "Could not load the install location";
    fds_path_free(&path);
}

void settings_window_open(App *a)
{
    a->modal = true;
    a->draft_ram = a->ram;
    a->settings_error = set_draft_path(a, &a->install_dir) ? NULL : "Could not load the install location";
}

void settings_window_set_ram(App *a, f32 fraction)
{
    const f32 value = fminf(1, fmaxf(0, fraction));
    a->draft_ram = RAM_MIN + (s32)roundf(value * (RAM_MAX - RAM_MIN) / (f32)RAM_STEP) * RAM_STEP;
}

void settings_window_browse(App *a)
{
    a->settings_error = NULL;
    a->editing = EDIT_NONE;
    set_draft_text(a, sb_to_cstr(&a->draft_path_text), "Enter a valid absolute path before browsing");
    if (!a->settings_error)
        a->picking = folder_picker_begin(&a->draft_dir);
}

void settings_window_reset_path(App *a)
{
    a->settings_error = NULL;
    FdsPath path zeroe;
    if (!settings_default_install_dir(&path))
    {
        a->settings_error = "No default folder on this system, enter one";
        return;
    }
    if (!set_draft_path(a, &path))
        a->settings_error = "Could not load the default install location";
    fds_path_free(&path);
}

// Creates the folder `target` and moves the installed game into it, so
// nothing is downloaded twice. Returns what went wrong, or NULL.
static const char *move_install(const App *a, const FdsPath *target)
{
    char *to = fds_path_format(target, FDS_PATH_NATIVE);
    char *from = fds_path_format(&a->install_dir, FDS_PATH_NATIVE);
    const char *error = NULL;
    if (!to)
        error = INVALID_PATH;
    else if (fds_dir_create_all(to) != 0)
        error = "Cannot create this folder, pick another one";
    else if (from && a->state == PREPARING)
        error = "Wait until the game has started";
    else if (from && !game_move_install(from, to))
        error = "Cannot move the installed game there, pick a folder on the same disk";
    fds_free(from);
    fds_free(to);
    return error;
}

void settings_window_save(App *a)
{
    FdsPath target zeroe;
    const char *error =
        parse_install_path(sb_to_cstr(&a->draft_path_text), &target) ? move_install(a, &target) : INVALID_PATH;
    if (error)
    {
        fds_path_free(&target);
        a->settings_error = error;
        if (error == INVALID_PATH)
            app_edit(a, EDIT_PATH);
        return;
    }
    fds_path_free(&a->install_dir);
    a->install_dir = target;
    a->ram = a->draft_ram;
    a->modal = false;
    a->editing = EDIT_NONE;
    settings_save(a);
}

void settings_window_poll(App *a)
{
    if (!a->picking)
        return;
    char chosen[PATH_CAP];
    const PickResult result = folder_picker_poll(chosen, sizeof(chosen));
    if (result == PICK_RUNNING)
        return;
    a->picking = false;
    // The dialog can outlive the window it was opened from.
    if (!a->modal)
        return;
    if (result == PICK_CHOSEN)
        set_draft_text(a, chosen, "The selected folder is not a valid absolute path");
    if (result == PICK_UNAVAILABLE)
    {
        a->settings_error = "No folder dialog found (install zenity or kdialog), so type the path instead";
        app_edit(a, EDIT_PATH);
    }
}
