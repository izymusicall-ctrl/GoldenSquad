#include "app.h"
#include "account.h"
#include "auth.h"
#include "folder_picker.h"
#include "game.h"
#include "play.h"
#include "settings.h"
#include "settings_window.h"
#include "signin.h"
#include "updater.h"

// What the launcher does with a click or a key, and what it picks up from
// its background work every frame. The windows themselves live in account.h,
// settings_window.h and play.h.

#define RESTART_DELAY 1.2 // seconds to read "Restarting" before the new version starts

void app_init(App *a)
{
    a->nickname = sb_from_cstr("GoldenPlayer");
    // Room for the longest password up front: a buffer that grows would leave
    // copies of it behind in freed memory.
    a->password = sb_from_cstr("");
    sb_reserve(&a->password, PASSWORD_LIMIT + 1);
    a->password_repeat = sb_from_cstr("");
    sb_reserve(&a->password_repeat, PASSWORD_LIMIT + 1);
    a->draft_path_text = sb_from_cstr("");
    a->ram = RAM_DEFAULT;
    a->draft_ram = RAM_DEFAULT;
    if (!settings_default_install_dir(&a->install_dir))
        fds_log(FWARN, "No default install folder, the player has to choose one");
    settings_load(a);
}

void app_shutdown(App *a)
{
    settings_save(a);
    auth_wipe(a->password.items, a->password.capacity);
    sb_free(&a->password);
    auth_wipe(a->password_repeat.items, a->password_repeat.capacity);
    sb_free(&a->password_repeat);
    auth_wipe(&a->account, sizeof(a->account));
    sb_free(&a->draft_path_text);
    fds_path_free(&a->install_dir);
    fds_path_free(&a->draft_dir);
    folder_picker_shutdown();
    game_shutdown();
    signin_shutdown();
    auth_shutdown();
    updater_shutdown();
}

// Windows
// ================================================================================================================

bool update_window_visible(const App *a)
{
    if (a->update_dismissed)
        return false;
    switch (a->update.stage)
    {
    case UPDATE_DOWNLOADING:
    case UPDATE_UNPACKING:
    case UPDATE_INSTALLING:
    case UPDATE_RESTART:
        return true;
    case UPDATE_FAILED:
        // A failed check (offline, GitHub down) stays quiet; a failed update does not.
        return a->update.latest[0] != '\0';
    case UPDATE_IDLE:
    case UPDATE_DISABLED:
    case UPDATE_CHECKING:
    case UPDATE_UP_TO_DATE:
        break;
    }
    return false;
}

bool update_checked(const App *a)
{
    return a->update.stage != UPDATE_IDLE && a->update.stage != UPDATE_CHECKING;
}

AppWindow app_window(const App *a)
{
    if (update_window_visible(a))
        return WINDOW_UPDATE;
    if (a->reader)
        return WINDOW_READER;
    if (a->account_window)
        return WINDOW_ACCOUNT;
    if (a->modal)
        return WINDOW_SETTINGS;
    return WINDOW_MAIN;
}

AppWindow app_window_of(Control c)
{
    if (c >= UPDATE_RETRY)
        return WINDOW_UPDATE;
    if (c >= READER_CLOSE)
        return WINDOW_READER;
    if (c >= ACCOUNT_CLOSE)
        return WINDOW_ACCOUNT;
    if (c >= SLIDER)
        return WINDOW_SETTINGS;
    return WINDOW_MAIN;
}

// Controls
// ================================================================================================================

bool app_enabled(const App *a, Control c)
{
    if (c == NONE || app_window_of(c) != app_window(a))
        return false;
    if (c >= BUILD_FIRST && c <= BUILD_LAST)
        return a->state != PREPARING;
    if (c >= NEWS_FIRST && c <= NEWS_LAST)
        return (s32)(c - NEWS_FIRST) < a->feed.count;
    if (c >= READER_ITEM_FIRST && c <= READER_ITEM_LAST)
        return (s32)(c - READER_ITEM_FIRST) < a->feed.count;
    // A start in progress still uses the account, so it stays until the start is over.
    if (c == NICK || c == ACCOUNT)
        return a->state != PREPARING && !a->signing_in;
    if (c == PLAY)
        return a->state != PREPARING;
    if (c == BROWSE)
        return !a->picking;
    if (c == ACCOUNT_LOGIN_TAB || c == ACCOUNT_REGISTER_TAB || c == ACCOUNT_SUBMIT)
        return !a->signing_in;
    if (c == ACCOUNT_REPEAT)
        return a->registering;
    if (c == UPDATE_RETRY || c == UPDATE_SKIP)
        return a->update.stage == UPDATE_FAILED;
    return true;
}

static void open_news(App *a, s32 index)
{
    FDS_ASSERT(index >= 0 && index < a->feed.count, "News index out of range");
    a->reader = true;
    a->reader_item = index;
}

static void select_build(App *a, usize index)
{
    a->selected = index;
    a->progress = 0;
    a->state = READY;
}

void app_activate(App *a, Control c)
{
    if (!app_enabled(a, c))
        return;
    if (c >= BUILD_FIRST && c <= BUILD_LAST)
    {
        select_build(a, (usize)(c - BUILD_FIRST));
        return;
    }
    if (c >= NEWS_FIRST && c <= NEWS_LAST)
    {
        open_news(a, (s32)(c - NEWS_FIRST));
        return;
    }
    if (c >= READER_ITEM_FIRST && c <= READER_ITEM_LAST)
    {
        open_news(a, (s32)(c - READER_ITEM_FIRST));
        return;
    }
    switch (c)
    {
    case NICK:
        account_open(a, false, NULL);
        break;
    case ACCOUNT:
        if (app_signed_in(a))
            account_sign_out(a);
        else
            account_open(a, false, NULL);
        break;
    case SETTINGS:
        settings_window_open(a);
        break;
    case PLAY:
        play_start(a);
        break;
    case PATH:
        a->settings_error = NULL;
        break;
    case BROWSE:
        settings_window_browse(a);
        break;
    case PATH_RESET:
        settings_window_reset_path(a);
        break;
    case SAVE:
        settings_window_save(a);
        break;
    case ACCOUNT_CLOSE:
        account_close(a);
        break;
    case ACCOUNT_LOGIN_TAB:
    case ACCOUNT_REGISTER_TAB:
        account_show_tab(a, c == ACCOUNT_REGISTER_TAB);
        break;
    case ACCOUNT_SUBMIT:
        account_submit(a);
        break;
    case READER_CLOSE:
        a->reader = false;
        break;
    case UPDATE_RETRY:
        updater_retry();
        break;
    case UPDATE_SKIP:
        a->update_dismissed = true;
        break;
    // The slider and the text fields react to the press itself (ui/input.c);
    // the rows of builds and news are handled above.
    case NONE:
    case SLIDER:
    case ACCOUNT_NICK:
    case ACCOUNT_PASSWORD:
    case ACCOUNT_REPEAT:
    case BUILD_FIRST:
    case BUILD_LAST:
    case NEWS_FIRST:
    case NEWS_LAST:
    case READER_ITEM_FIRST:
    case READER_ITEM_LAST:
    case CONTROL_COUNT:
        break;
    }
}

void app_escape(App *a)
{
    // One thing at a time: the field, then the topmost window. The update
    // window stays: only its own buttons answer it.
    if (a->editing != EDIT_NONE)
        a->editing = EDIT_NONE;
    else if (update_window_visible(a))
        return;
    else if (a->reader)
        a->reader = false;
    else if (a->account_window)
        account_close(a);
    else
        a->modal = false;
}

void app_greet(App *a)
{
    if (a->account_offered || app_window(a) != WINDOW_MAIN)
        return;
    a->account_offered = true;
    if (!app_signed_in(a))
        account_open(a, false, NULL);
}

// Text fields
// ================================================================================================================

typedef struct
{
    Control control; // the field on screen
    SB *text;
    usize limit; // bytes, without the '\0'
    bool (*accept)(s32 codepoint);
} TextField;

static bool nickname_char(s32 ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_';
}

// Anything printable: a path may hold any letter, and the account server
// decides what makes a good password.
static bool printable_char(s32 ch)
{
    return ch >= 0x20 && ch != 0x7F;
}

// The field `field` types into; `text` is NULL for EDIT_NONE.
static TextField text_field(App *a, EditField field)
{
    switch (field)
    {
    case EDIT_NICK:
        return (TextField){ACCOUNT_NICK, &a->nickname, NICK_LIMIT, nickname_char};
    case EDIT_PASSWORD:
        return (TextField){ACCOUNT_PASSWORD, &a->password, PASSWORD_LIMIT, printable_char};
    case EDIT_REPEAT:
        return (TextField){ACCOUNT_REPEAT, &a->password_repeat, PASSWORD_LIMIT, printable_char};
    case EDIT_PATH:
        return (TextField){PATH, &a->draft_path_text, PATH_CAP - 1, printable_char};
    case EDIT_NONE:
        break;
    }
    return (TextField){0};
}

Control app_field_control(EditField field)
{
    static const Control controls[] = {
        [EDIT_NONE] = NONE,           [EDIT_NICK] = ACCOUNT_NICK, [EDIT_PASSWORD] = ACCOUNT_PASSWORD,
        [EDIT_REPEAT] = ACCOUNT_REPEAT, [EDIT_PATH] = PATH,
    };
    FDS_ASSERT((usize)field < array_len(controls), "Unknown text field");
    return controls[field];
}

EditField app_control_field(Control c)
{
    for (EditField field = EDIT_NICK; field <= EDIT_PATH; field++)
        if (app_field_control(field) == c)
            return field;
    return EDIT_NONE;
}

void app_edit(App *a, EditField field)
{
    // Only a field of the open window can be typed into.
    const Control c = app_field_control(field);
    a->editing = c != NONE && app_enabled(a, c) ? field : EDIT_NONE;
}

// The field being edited, if its window is still the one on top.
static TextField edited_field(App *a)
{
    const TextField field = text_field(a, a->editing);
    return field.text && app_enabled(a, field.control) ? field : (TextField){0};
}

bool app_type(App *a, s32 codepoint)
{
    const TextField field = edited_field(a);
    if (!field.text || !field.accept(codepoint))
        return false;
    const usize size = fds_utf8_size((u32)codepoint);
    if (size == 0 || field.text->count + size > field.limit)
        return false;
    return sb_append_codepoint(field.text, (u32)codepoint) > 0;
}

bool app_erase(App *a)
{
    const TextField field = edited_field(a);
    return field.text && sb_pop_codepoint(field.text) > 0;
}

void app_enter(App *a)
{
    // Enter anywhere in the account window presses its button.
    if (app_window(a) == WINDOW_ACCOUNT)
        account_submit(a);
    else
        a->editing = EDIT_NONE;
}

void app_next_field(App *a)
{
    if (app_window(a) != WINDOW_ACCOUNT)
        return;
    switch (a->editing)
    {
    case EDIT_NICK:
        app_edit(a, EDIT_PASSWORD);
        break;
    case EDIT_PASSWORD:
        app_edit(a, a->registering ? EDIT_REPEAT : EDIT_NICK);
        break;
    case EDIT_NONE:
    case EDIT_REPEAT:
    case EDIT_PATH:
        app_edit(a, EDIT_NICK);
        break;
    }
}

// Background work
// ================================================================================================================

// Restarts into the version the updater installed, after a moment to read
// "Restarting", and never while a game is starting or running: that would
// cancel the start, or let a second game start in the same folder.
static void restart_when_updated(App *a)
{
    if (a->update.stage != UPDATE_RESTART || a->update_dismissed || a->state == PREPARING || a->state == PLAYING)
        return;
    const f64 now = fds_time_now();
    if (a->restart_at == 0)
        a->restart_at = now + RESTART_DELAY;
    else if (now >= a->restart_at)
        a->restart = true;
}

void app_tick(App *a)
{
    updater_poll(&a->update);
    restart_when_updated(a);
    settings_window_poll(a);
    play_poll(a);
    account_poll(a);
    // A window that closed takes its text field with it.
    if (a->editing != EDIT_NONE && !app_enabled(a, app_field_control(a->editing)))
        a->editing = EDIT_NONE;
}

bool app_busy(const App *a)
{
    return a->update.stage == UPDATE_CHECKING || update_window_visible(a) || a->picking || a->state == PREPARING ||
           a->signing_in;
}
