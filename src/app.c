#include "app.h"
#include "theme.h"
#include "assets.h"
#include "views.h"
#include "news.h"
#include "settings.h"
#include "folder_picker.h"
#include "updater.h"
#include "game.h"
#include "auth.h"
#include "signin.h"
#include <math.h>
#include <string.h>

bool app_init(App *a)
{
    assets_locate();
    a->assets = &a->assets_storage;
    a->feed = &a->feed_storage;
    a->update = &a->update_storage;
    a->task = &a->task_storage;
    a->anim = &a->anim_storage;
    account_init(&a->account);
    a->nickname = STRBUF_ARRAY(a->nickname_storage);
    FDS_ASSERT(strbuf_set(&a->nickname, "GoldenPlayer"), "Default nickname does not fit its storage");
    a->draft_ram = RAM_DEFAULT;
    a->ram = RAM_DEFAULT;
    a->password = sb_new();
    a->draft_path_text = sb_new();
    a->password_repeat = sb_new();
    sb_reserve(&a->password_repeat, PASSWORD_LIMIT + 1);
    sb_reserve(&a->password, PASSWORD_LIMIT + 1);

    if (!settings_default_install_dir(&a->install_dir))
        fds_log(FWARN, "No default install folder, the player has to choose one");
    settings_load(a);

    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN);
    InitWindow(WINDOW_W, WINDOW_H, "GoldenSquad");

    if (!IsWindowReady())
        return false;

    fit_initial_window();
    SetExitKey(KEY_NULL);
    SetTargetFPS(FPS);
    assets_load(a->assets);
    news_load(a->feed, NEWS_DIR);

    updater_start(GetApplicationDirectory());
    a->splash = true;
    a->splash_epoch = GetTime();
    return true;
}

void app_shutdown(App *a)
{
    DisableEventWaiting();
    settings_save(a);
    auth_wipe(a->password.items, a->password.capacity);
    sb_free(&a->password);
    auth_wipe(a->password_repeat.items, a->password_repeat.capacity);
    sb_free(&a->password_repeat);
    account_clear(&a->account);
    sb_free(&a->draft_path_text);
    fds_path_free(&a->install_dir);
    fds_path_free(&a->draft_dir);
    folder_picker_shutdown();
    game_shutdown();
    signin_shutdown();
    auth_shutdown();
    updater_shutdown();
    news_unload(a->feed);
    assets_unload(a->assets);
    CloseWindow();
}

// Controls belong to a layer; only the topmost open layer reacts. The splash
// has no controls: nothing reacts until its curtain has opened.
// Controls belong to a layer; only the topmost open layer reacts. The splash
// has no controls: nothing reacts until its curtain has opened.
typedef enum
{
    LAYER_MAIN,
    LAYER_SETTINGS,
    LAYER_ACCOUNT,
    LAYER_READER,
    LAYER_UPDATE,
    LAYER_SPLASH,
} UiLayer;

static UiLayer layer_of(Control c)
{
    if (c >= UPDATE_RETRY) return LAYER_UPDATE;
    if (c >= READER_CLOSE)  return LAYER_READER;
    if (c >= ACCOUNT_CLOSE) return LAYER_ACCOUNT;
    if (c >= SLIDER)        return LAYER_SETTINGS;
    return LAYER_MAIN;
}

// The update window covers everything once a newer version is on its way.
bool update_window_visible(const App *a)
{
    if (a->update_dismissed)
        return false;
    switch (a->update->stage)
    {
    case UPDATE_IDLE:
    case UPDATE_DISABLED:
    case UPDATE_CHECKING:
    case UPDATE_UP_TO_DATE:
        return false;
    case UPDATE_DOWNLOADING:
    case UPDATE_UNPACKING:
    case UPDATE_INSTALLING:
    case UPDATE_RESTART:
        return true;
    case UPDATE_FAILED:
        // A failed check (offline, GitHub down) stays quiet; a failed update does not.
        return a->update->latest[0] != '\0';
    default:
        return false;
    }
}

bool update_checked(const App *a)
{
    return a->update->stage != UPDATE_IDLE && a->update->stage != UPDATE_CHECKING;
}

//TODO: refactor 
bool app_signed_in(const App *a)
{
    return a->account.name.count > 0 &&
           a->nickname.count > 0 &&
           strbuf_eq(&a->account.name, &a->nickname);
}

static UiLayer top_layer(const App *a)
{
    if (a->splash || a->anim->open < 1) return LAYER_SPLASH;
    if (a->splash || a->anim->open < 1) return LAYER_SPLASH;
    if (update_window_visible(a)) return LAYER_UPDATE;
    if (a->reader) return LAYER_READER;
    if (a->account_window) return LAYER_ACCOUNT;
    if (a->modal)  return LAYER_SETTINGS;
    return LAYER_MAIN;
}

static Control target_at(const App *a, const Layout *l, Vector2 mouse)
{
   
    switch (top_layer(a))
    {
    case LAYER_SPLASH:
        return NONE;
    case LAYER_UPDATE:
    {
        if (a->update->stage != UPDATE_FAILED)
            return NONE;
        if (CheckCollisionPointRec(mouse, l->update_retry))
            return UPDATE_RETRY;
        if (CheckCollisionPointRec(mouse, l->update_skip))
            return UPDATE_SKIP;
        return NONE;
    }
    case LAYER_READER:
    {
        if (CheckCollisionPointRec(mouse, l->reader_close))
            return READER_CLOSE;
        if (!CheckCollisionPointRec(mouse, l->reader_list))
            return NONE;
        for (s32 i = 0; i < a->feed->count; i++)
            if (CheckCollisionPointRec(mouse, reader_item_rect(l, i, a->reader_items.offset)))
                return (Control)(READER_ITEM_FIRST + i);
        return NONE;
    }
    case LAYER_SETTINGS:
    {
        Rectangle hit = l->slider;
        hit.y -= theme.thumb;
        hit.height += 2 * theme.thumb;
        hit.x -= theme.thumb;
        hit.width += 2 * theme.thumb;
        if (CheckCollisionPointRec(mouse, hit))
            return SLIDER;
        if (CheckCollisionPointRec(mouse, l->path))
            return PATH;
        if (CheckCollisionPointRec(mouse, l->browse) && !a->picking)
            return BROWSE;
        if (CheckCollisionPointRec(mouse, l->path_reset))
            return PATH_RESET;
        if (CheckCollisionPointRec(mouse, l->save))
            return SAVE;
        return NONE;
    }
    case LAYER_ACCOUNT:
    {
        const struct
        {
            Rectangle r;
            Control control;
        } targets[] = {
            {l->account_close, ACCOUNT_CLOSE},       {l->account_login_tab, ACCOUNT_LOGIN_TAB},
            {l->account_register_tab, ACCOUNT_REGISTER_TAB}, {l->account_nick, ACCOUNT_NICK},
            {l->account_password, ACCOUNT_PASSWORD}, {l->account_repeat, ACCOUNT_REPEAT},
            {l->account_submit, ACCOUNT_SUBMIT},
        };
        for (usize i = 0; i < array_len(targets); i++)
            if (CheckCollisionPointRec(mouse, targets[i].r) && (targets[i].control != ACCOUNT_REPEAT || a->registering))
                return targets[i].control;
        return NONE;
    }
    case LAYER_MAIN:
        break;
    }
    // A start in progress still uses the account, so it stays until the start is over.
    if (CheckCollisionPointRec(mouse, l->nick) && a->state != PREPARING && !a->signing_in)
        return NICK;
    if (CheckCollisionPointRec(mouse, l->account) && a->state != PREPARING && !a->signing_in)
        return ACCOUNT;
    if (CheckCollisionPointRec(mouse, l->settings))
        return SETTINGS;
    if (CheckCollisionPointRec(mouse, l->play) && a->state != PREPARING)
        return PLAY;
    for (s32 i = 0; i < BUILD_COUNT; i++)
        if (CheckCollisionPointRec(mouse, l->builds[i]))
            return (Control)(BUILD_FIRST + i);
    for (s32 i = 0; i < NEWS_COUNT && i < a->feed->count; i++)
        if (CheckCollisionPointRec(mouse, l->news[i]))
            return (Control)(NEWS_FIRST + i);
    return NONE;
}

static bool nickname_char(s32 ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_';
}

static void edit_strbuf(App *a, StrBuf *text, usize limit, bool (*accept)(s32))
{
    for (s32 ch = GetCharPressed(); ch; ch = GetCharPressed())
    {
        if (!accept(ch))
            continue;
        s32 size = 0;
        const char *utf8 = CodepointToUTF8(ch, &size);
        if (text->count + (usize)size > limit)
            continue;
        FDS_ASSERT(strbuf_append_n(text, utf8, (usize)size), "Typed text exceeds its fixed buffer");
        a->caret_epoch = GetTime();
    }

    if (text->count > 0 && (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)))
    {
        usize new_len = text->count - 1;
        while (new_len > 0 && ((u8)text->data[new_len] & 0xC0) == 0x80)
            new_len--;
        strbuf_truncate(text, new_len);
        a->caret_epoch = GetTime();
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
        a->editing = EDIT_NONE;
}

static bool path_char(s32 ch)
{
    return ch >= 0x20 && ch != 0x7F;
}

// Anything printable: the account server decides what makes a good password.
static bool password_char(s32 ch)
{
    return ch >= 0x20 && ch != 0x7F;
}
// TODO: try to understand meaning of this function
// Appends typed characters (UTF-8 encoded) and handles backspace, which
// removes a whole UTF-8 sequence. `limit` counts bytes, without the '\0'.
static void edit_text(App *a, SB *text, usize limit, bool (*accept)(s32))
{
    for (s32 ch = GetCharPressed(); ch; ch = GetCharPressed())
    {
        if (!accept(ch))
            continue;
        s32 size = 0;
        const char *utf8 = CodepointToUTF8(ch, &size);
        if (text->count + (usize)size > limit)
            continue;

        sb_append_n(text, utf8, (usize)size); 
        sb_append_null(text); 
        a->caret_epoch = GetTime();
    }

    if (text->count > 0 && (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)))
    {
        do
            text->count--;
        while (text->count > 0 && ((u8)text->items[text->count] & 0xC0) == 0x80);

        text->items[text->count] = '\0';
        a->caret_epoch = GetTime();
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
        a->editing = EDIT_NONE;
}

static void start_editing(App *a, EditField field)
{
    a->editing = field;
    a->caret_epoch = GetTime();
}

static void clear_password(App *a)
{
    auth_wipe(a->password.items, a->password.capacity);
    a->password.count = 0;
    auth_wipe(a->password_repeat.items, a->password_repeat.capacity);
    a->password_repeat.count = 0;
}

// Opens the account window on the sign-in or the create-account tab, with
// `error` (the server's answer to the last try) or no message.
static void open_account(App *a, bool registering, const char *error)
{
    a->account_window = true;
    a->registering = registering;

    a->account_error.count = 0;
    sb_append(&a->account_error, error ? error : "");
    
    start_editing(a, a->nickname.count >= 3 ? EDIT_PASSWORD : EDIT_NICK);
}

static bool same_account(const Account *x, const Account *y)
{
    return strbuf_eq(&x->name, &y->name) && strbuf_eq(&x->token, &y->token) &&
           strbuf_eq(&x->server, &y->server);
}

// Ends the saved session: the server revokes the token in the background and
// the next Play asks for the password again.
static void sign_out(App *a)
{
    if (a->account.name.count > 0)
        auth_logout_start(&a->account);
    account_clear(&a->account);
    settings_save(a);
    if (a->state == NEED_PASSWORD)
        a->state = READY;
}

// Keeps what Play learned about the account. A new session replaces the
// saved one and the password it took is wiped; a session the server no
// longer accepts is forgotten and the password field asks for the password.
static void follow_account(App *a, const GameAccount *account)
{
    switch (account->event)
    {
    case GAME_ACCOUNT_NONE:
        return;
    case GAME_ACCOUNT_SIGNED_IN:
        clear_password(a);
        a->account_window = false;
        if (a->editing == EDIT_PASSWORD || a->editing == EDIT_REPEAT)
            a->editing = EDIT_NONE;
        // The server spells the name its own way, the launcher follows it.
        if (!strbuf_set_sv(&a->nickname, strbuf_to_sv(&account->account.name)))
            FDS_ASSERT(false, "Signed-in nickname does not fit its storage");
        if (!same_account(&a->account, &account->account))
        {
            FDS_ASSERT(account_copy(&a->account, &account->account), "Could not save game account");
            settings_save(a);
        }
        return;
    case GAME_ACCOUNT_NEED_PASSWORD:
        // No session, or one the server no longer accepts: sign in again.
        if (a->account.name.count > 0)
        {
            account_clear(&a->account);
            settings_save(a);
        }
        a->state = NEED_PASSWORD;
        open_account(a, false, a->task->error);
        return;
    }
}

static bool parse_install_path(const char *text, FdsPath *path)
{
    FDS_ASSERT(path != NULL, "Install path output is NULL");
    if (fds_path_parse(path, text, FDS_PATH_NATIVE) != FDS_PATH_OK ||
        fds_path_validate(path, FDS_PATH_NATIVE) != FDS_PATH_OK ||
        !fds_path_is_absolute(path, FDS_PATH_NATIVE))
    {
        fds_path_free(path);
        return false;
    }

    fds_path_normalize(path);
    return true;
}

static bool set_draft_path(App *a, const FdsPath *path)
{
    FDS_ASSERT(a != NULL && path != NULL, "Invalid arguments to set_draft_path()");
    FdsPath copy zeroe;
    if (!fds_path_copy(&copy, path))
        return false;

    char *text = fds_path_format(path, FDS_PATH_NATIVE);
    if (!text)
    {
        fds_path_free(&copy);
        return false;
    }

    fds_path_free(&a->draft_dir);
    a->draft_dir = copy;
    sb_free(&a->draft_path_text);
    a->draft_path_text = sb_from_cstr(text);
    fds_free(text);
    return true;
}

static void open_news(App *a, s32 index)
{
    FDS_ASSERT(index >= 0 && index < a->feed->count, "News index out of range");
    a->reader_item = index;
    // While the reader is still unfolding, hold the text back until it is open.
    a->reader_epoch = GetTime() + (a->anim->reader < 1 ? 0.45 * (f64)(1 - a->anim->reader) : 0);
    a->reader_text = (Scroll){0};
}

static void save_settings(App *a)
{
    FdsPath install_dir zeroe;
    if (!parse_install_path(sb_to_temp_cstr(&a->draft_path_text), &install_dir))
    {
        a->settings_error = SV("Enter a valid absolute path");
        start_editing(a, EDIT_PATH);
        return;
    }

    char *dir = fds_path_format(&install_dir, FDS_PATH_NATIVE);
    if (!dir)
    {
        fds_path_free(&install_dir);
        a->settings_error = SV("Enter a valid absolute path");
        start_editing(a, EDIT_PATH);
        return;
    }

    if (fds_dir_create_all(dir) != 0)
    {
        a->settings_error = SV("Cannot create this folder, pick another one");
        fds_free(dir);
        fds_path_free(&install_dir);
        return;
    }

    // The installed game moves along, so nothing is downloaded twice.
    char *old_dir = fds_path_format(&a->install_dir, FDS_PATH_NATIVE);
    const char *error = NULL;
    if (old_dir && a->state == PREPARING)
        error = "Wait until the game has started";
    else if (old_dir && !game_move_install(old_dir, dir))
        error = "Cannot move the installed game there, pick a folder on the same disk";
    fds_free(old_dir);
    fds_free(dir);
    if (error)
    {
        a->settings_error = sv_from_cstr(error);
        fds_path_free(&install_dir);
        return;
    }
    fds_path_free(&a->install_dir);
    a->install_dir = install_dir;
    a->ram = a->draft_ram;
    a->modal = false;
    a->editing = EDIT_NONE;
    settings_save(a);
}

// Follows Play: the progress while preparing, then the game. The window hides
// while the game runs (main() stops drawing then) and comes back when it
// closes, or when it could not start.
static void follow_game(App *a)
{
    GameAccount account;
    game_poll(a->task, &account);
    // No total means a step whose length is unknown, shown as a spinner.
    a->progress = a->task->total > 0 ? fminf(1, (f32)a->task->done / (f32)a->task->total) : -1;
    const bool ended = a->task->state == TASK_DONE || a->task->state == TASK_FAILED;
    if (a->task->state == TASK_PLAYING && a->state != PLAYING)
    {
        a->state = PLAYING;
        a->progress = 0;
        SetWindowState(FLAG_WINDOW_HIDDEN);
    }
    else if (ended)
    {
        if (a->state == PLAYING)
        {
            ClearWindowState(FLAG_WINDOW_HIDDEN);
            SetWindowFocused();
        }
        a->state = a->task->state == TASK_DONE ? READY : LAUNCH_FAILED;
        a->progress = 0;
    }
    // After the state: a start that needs the password ends in NEED_PASSWORD.
    follow_account(a, &account);
    account_clear(&account.account);
}

// Starts preparing and then starting the selected build; app_update()
// follows the progress.
static void play(App *a)
{
    const Build *build = &builds[a->selected];
    if (!build->pack)
    {
        a->state = UNAVAILABLE;
        return;
    }
    char *root = fds_path_format(&a->install_dir, FDS_PATH_NATIVE);
    if (!root)
    {
        a->state = LAUNCH_FAILED;
        snprintf(a->task->error, sizeof(a->task->error), "Choose an install folder in the settings");
        return;
    }
    game_start(build->pack, root, build->id, strbuf_cstr(&a->nickname),
               app_signed_in(a) ? &a->account : NULL,
               a->ram);
    fds_free(root);
    a->state = PREPARING;
}

// The pack.json that names the account server: the selected build's, or the
// first build that has one.
static const char *account_pack(const App *a)
{
    if (builds[a->selected].pack)
        return builds[a->selected].pack;
    for (usize i = 0; i < BUILD_COUNT; i++)
        if (builds[i].pack)
            return builds[i].pack;
    return NULL;
}

// Checks what can be checked here, then asks the server in the background;
// follow_sign_in() keeps the session. Nothing starts the game.
static void submit_account(App *a)
{
    if (a->signing_in)
        return;
    const char *pack = account_pack(a);
    const char *error = NULL;
    EditField fix = EDIT_NONE;
    if (a->nickname.count < 3)
    {
        error = "The nickname needs 3 to 16 letters, digits or _";
        fix = EDIT_NICK;
    }
    else if (a->password.count == 0)
    {
        error = "Enter your password";
        fix = EDIT_PASSWORD;
    }
    else if (a->registering && a->password.count < 6)
    {
        error = "The password needs at least 6 characters";
        fix = EDIT_PASSWORD;
    }
    else if (a->registering && strcmp(sb_to_temp_cstr(&a->password), sb_to_temp_cstr(&a->password_repeat)) != 0)
    {
        error = "The passwords do not match, type the second one again";
        auth_wipe(a->password_repeat.items, a->password_repeat.capacity);
        a->password_repeat.count = 0;
        fix = EDIT_REPEAT;
    }
    else if (!pack)
        error = "No build has a server with accounts yet";
    if (error)
    {
        //TODO: refactor
        sb_append(&a->account_error, error);
        if (fix != EDIT_NONE)
            start_editing(a, fix);
        return;
    }
    signin_start(pack, strbuf_cstr(&a->nickname), sb_to_temp_cstr(&a->password), a->registering);
    auth_wipe(a->password_repeat.items, a->password_repeat.capacity);
    a->password_repeat.count = 0;
    a->account_error.count = 0;
    a->editing = EDIT_NONE;
    a->signing_in = true;
}

// Keeps the session the account window got. A refusal comes back into the
// window, with the password to type again.
static void follow_sign_in(App *a)
{
    SignIn result;
    signin_poll(&result);
    if (result.state != TASK_DONE && result.state != TASK_FAILED)
        return;
    a->signing_in = false;
    clear_password(a);
    if (result.state == TASK_FAILED)
    {
        sb_append(&a->account_error, result.error);
        if (a->account_window)
            start_editing(a, EDIT_PASSWORD);
        return;
    }
    // The server's spelling of the name is the one the game must use.
    if (!strbuf_set_sv(&a->nickname, strbuf_to_sv(&result.account.name)))
        FDS_ASSERT(false, "Signed-in nickname does not fit its storage");
    FDS_ASSERT(account_copy(&a->account, &result.account), "Could not save sign-in account");
    account_clear(&result.account);
    a->account_window = false;
    a->editing = EDIT_NONE;
    if (a->state == NEED_PASSWORD)
        a->state = READY;
    settings_save(a);
}

static void activate(App *a, Control c)
{
    if (c >= BUILD_FIRST && c <= BUILD_LAST && a->state != PREPARING)
    {
        a->selected = (usize)(c - BUILD_FIRST);
        a->progress = 0;
        a->state = READY;
    }
    else if (c >= NEWS_FIRST && c <= NEWS_LAST)
    {
        a->reader = true;
        a->reader_items = (Scroll){0};
        open_news(a, (s32)(c - NEWS_FIRST));
    }
    else if (c >= READER_ITEM_FIRST && c <= READER_ITEM_LAST)
    {
        s32 index = (s32)(c - READER_ITEM_FIRST);
        if (index != a->reader_item)
            open_news(a, index);
    }
    else if (c == UPDATE_RETRY)
    {
        updater_retry();
    }
    else if (c == UPDATE_SKIP)
    {
        a->update_dismissed = true;
    }
    else if (c == READER_CLOSE)
    {
        a->reader = false;
    }
    else if (c == NICK)
    {
        open_account(a, false, NULL);
    }
    else if (c == ACCOUNT)
    {
        if (app_signed_in(a))
            sign_out(a);
        else
            open_account(a, false, NULL);
    }
    else if (c == ACCOUNT_CLOSE)
    {
        a->account_window = false;
        a->editing = EDIT_NONE;
    }
    else if ((c == ACCOUNT_LOGIN_TAB || c == ACCOUNT_REGISTER_TAB) && !a->signing_in)
    {
        a->registering = c == ACCOUNT_REGISTER_TAB;
        a->account_error.count = 0;
    }
    else if (c == ACCOUNT_SUBMIT)
    {
        submit_account(a);
    }
    else if (c == SETTINGS)
    {
        a->modal = true;
        a->draft_ram = a->ram;
        a->settings_error = set_draft_path(a, &a->install_dir)
                                ? SV_NULL
                                : SV("Could not load the install location");
        a->anim->ram = (f32)(a->ram - RAM_MIN) / (RAM_MAX - RAM_MIN);
    }
    else if (c == PATH)
    {
        a->settings_error.count = 0;
        start_editing(a, EDIT_PATH);
    }
    else if (c == BROWSE)
    {
        a->settings_error.count = 0;
        a->editing = EDIT_NONE;
        FdsPath path zeroe;
        if (!parse_install_path(sb_to_cstr(&a->draft_path_text), &path))
        {
            a->settings_error = SV("Enter a valid absolute path before browsing");
            return;
        }
        bool copied = set_draft_path(a, &path);
        fds_path_free(&path);
        if (!copied)
        {
            a->settings_error = SV("Could not load the install location");
            return;
        }
        a->picking = folder_picker_begin(&a->draft_dir);
    }
    else if (c == PATH_RESET)
    {
        a->settings_error.count = 0;
        FdsPath path zeroe;
        if (!settings_default_install_dir(&path))
            a->settings_error = SV("No default folder on this system, enter one");
        else
        {
            if (!set_draft_path(a, &path))
                a->settings_error = SV("Could not load the default install location");
            fds_path_free(&path);
        }
    }
    else if (c == SAVE)
    {
        save_settings(a);
    }
    else if (c == PLAY)
    {
        a->progress = 0;
        // Without a session the account window asks first, then plays.
        if (!builds[a->selected].pack)
            a->state = UNAVAILABLE;
        else if (app_signed_in(a))
            play(a);
        else
            open_account(a, false, NULL);
    }
}

static void poll_folder_picker(App *a)
{
    if (!a->picking)
        return;
    char chosen[PATH_CAP];
    PickResult result = folder_picker_poll(chosen, PATH_CAP);
    if (result == PICK_RUNNING)
        return;
    a->picking = false;
    if (result == PICK_CHOSEN && a->modal)
    {
        FdsPath path zeroe;
        if (!parse_install_path(chosen, &path))
            a->settings_error = SV("The selected folder is not a valid absolute path");
        else
        {
            if (!set_draft_path(a, &path))
                a->settings_error = SV("Could not load the selected folder");
            fds_path_free(&path);
        }
    }
    if (result == PICK_UNAVAILABLE && a->modal)
    {
        a->settings_error = SV("No folder dialog found (install zenity or kdialog), so type the path instead");
        start_editing(a, EDIT_PATH);
    }
}

static inline bool approach(f32 *value, f32 target, f32 dt)
{
    const f32 rate = 14, epsilon = 0.002f;
    *value += (target - *value) * fminf(1, rate * dt);
    if (fabsf(target - *value) <= epsilon)
    {
        *value = target;
        return false;
    }
    return true;
}

// Moves at a constant speed, for animations that need a fixed duration.
static bool step_toward(f32 *value, f32 target, f32 dt, f32 duration)
{
    const f32 step = dt / duration;
    if (fabsf(target - *value) <= step)
    {
        bool moved = *value != target;
        *value = target;
        return moved;
    }
    *value += target > *value ? step : -step;
    return true;
}

// The splash stays until the update check has an answer, so a new version is
// found before the player starts clicking around, but never shorter than
// splash_min and never longer than splash_max: a slow network only keeps
// checking in the background, the top bar shows how it went.
static bool update_splash(App *a, f32 dt)
{
    if (a->splash)
    {
        const f64 shown = GetTime() - a->splash_epoch;
        if (shown >= (f64)theme.splash_min && (update_checked(a) || shown >= (f64)theme.splash_max))
            a->splash = false;
        return true;
    }
    return step_toward(&a->anim->open, 1, dt, theme.splash_open);
}

static void scroll_by(Scroll *s, f32 wheel, f32 content, f32 view)
{
    const f32 line = 3 * theme.reader_line;
    s->target = fminf(fmaxf(0, s->target - wheel * line), fmaxf(0, content - view));
}

static void update_reader_scroll(App *a, const Layout *l, Vector2 mouse)
{
    if (!a->reader)
        return;
    f32 wheel = GetMouseWheelMove();
    if (wheel == 0)
        return;
    if (CheckCollisionPointRec(mouse, l->reader_list))
        scroll_by(&a->reader_items, wheel, reader_items_height(a->feed->count), l->reader_list.height);
    else if (CheckCollisionPointRec(mouse, l->reader_body))
    {
        f32 content = news_article_height(a->assets, &a->feed->items[a->reader_item], l->reader_body.width);
        scroll_by(&a->reader_text, wheel, content, l->reader_body.height);
    }
}

// Applies input and advances launcher state; rendering is handled by src/ui.
bool app_update(App *a, const Layout *l, f32 dt)
{
    Vector2 mouse = GetMousePosition();
    bool focused = IsWindowFocused();
    updater_poll(a->update);
    Control hover = focused ? target_at(a, l, mouse) : NONE;
    poll_folder_picker(a);

    // Give the player a moment to read "Restarting" before the new version starts.
    if (a->update->stage == UPDATE_RESTART && !a->update_dismissed)
    {
        if (a->restart_at == 0)
            a->restart_at = GetTime() + 1.2;
        else if (GetTime() >= a->restart_at)
            a->restart = true;
    }
    if (!focused)
    {
        a->editing = EDIT_NONE;
        a->held = NONE;
    }
    if (top_layer(a) == LAYER_SPLASH)
    {
        a->editing = EDIT_NONE;
        a->held = NONE;
    }
    else if (top_layer(a) == LAYER_UPDATE)
    {
        // Nothing behind the update window reacts while it is open.
        a->editing = EDIT_NONE;
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            a->held = hover;
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        {
            if (a->held == hover)
                activate(a, hover);
            a->held = NONE;
        }
    }
    else if (IsKeyPressed(KEY_ESCAPE))
    {
        // Escape closes one thing at a time: the field, then the topmost window.
        if (a->editing != EDIT_NONE)
            a->editing = EDIT_NONE;
        else if (a->reader)
            a->reader = false;
        else if (a->account_window)
            a->account_window = false;
        else
            a->modal = false;
        a->held = NONE;
        hover = NONE;
    }
    else if (focused)
    {
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            a->held = hover;
            if (hover == ACCOUNT_NICK)
                start_editing(a, EDIT_NICK);
            else if (hover == ACCOUNT_PASSWORD)
                start_editing(a, EDIT_PASSWORD);
            else if (hover == ACCOUNT_REPEAT)
                start_editing(a, EDIT_REPEAT);
            else if (hover != PATH)
                a->editing = EDIT_NONE;
        }
        if (a->modal && a->held == SLIDER)
        {
            f32 value = fminf(1, fmaxf(0, (mouse.x - l->slider.x) / l->slider.width));
            a->draft_ram = RAM_MIN + (s32)roundf(value * (RAM_MAX - RAM_MIN) / (f32)RAM_STEP) * RAM_STEP;
        }
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
        {
            if (a->held == hover)
                activate(a, hover);
            a->held = NONE;
        }
        if (top_layer(a) == LAYER_ACCOUNT)
        {
            // Tab walks the fields of the open tab; Enter anywhere signs in.
            if (IsKeyPressed(KEY_TAB))
            {
                const EditField next[] = {[EDIT_NONE] = EDIT_NICK, [EDIT_NICK] = EDIT_PASSWORD,
                                          [EDIT_PASSWORD] = a->registering ? EDIT_REPEAT : EDIT_NICK,
                                          [EDIT_REPEAT] = EDIT_NICK, [EDIT_PATH] = EDIT_NICK};
                start_editing(a, next[a->editing]);
            }
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
                submit_account(a);
            else if (a->editing == EDIT_NICK)
                edit_strbuf(a, &a->nickname, NICK_LIMIT, nickname_char);
            else if (a->editing == EDIT_PASSWORD)
                edit_text(a, &a->password, PASSWORD_LIMIT, password_char);
            else if (a->editing == EDIT_REPEAT)
                edit_text(a, &a->password_repeat, PASSWORD_LIMIT, password_char);
        }
        if (a->editing == EDIT_PATH && a->modal)
            edit_text(a, &a->draft_path_text, PATH_CAP - 1, path_char);
        update_reader_scroll(a, l, mouse);
    }
    if (a->state == PREPARING || a->state == PLAYING)
        follow_game(a);
    if (a->signing_in)
        follow_sign_in(a);

    // The logo coin only spins while the launcher has focus, so an unfocused
    // window can still fall back to event waiting and stay idle.
    // The splash coin keeps spinning even in the background: the splash is short.
    bool moving = update_splash(a, dt);
    if (focused || moving)
        a->anim->coin = fmodf(a->anim->coin + dt * theme.coin_speed, 2 * PI);
    moving = moving || focused;

    // A player without a session is asked once, as soon as the launcher shows.
    if (!a->account_offered && top_layer(a) == LAYER_MAIN)
    {
        a->account_offered = true;
        if (!app_signed_in(a))
            open_account(a, false, NULL);
    }

    const UiLayer layer = top_layer(a);
    for (s32 i = 1; i < CONTROL_COUNT; i++)
    {
        if (layer_of((Control)i) != layer)
        {
            a->anim->hover[i] = 0;
            continue;
        }
        bool editing = (i == ACCOUNT_NICK && a->editing == EDIT_NICK) ||
                       (i == ACCOUNT_PASSWORD && a->editing == EDIT_PASSWORD) ||
                       (i == ACCOUNT_REPEAT && a->editing == EDIT_REPEAT) || (i == PATH && a->editing == EDIT_PATH);
        f32 target = (hover == (Control)i || editing) ? 1 : 0;
        if (approach(&a->anim->hover[i], target, dt))
            moving = true;
    }
    if (approach(&a->anim->press, a->held == PLAY ? 1 : 0, dt))
        moving = true;
    if (a->modal && approach(&a->anim->ram, (f32)(a->draft_ram - RAM_MIN) / (RAM_MAX - RAM_MIN), dt))
        moving = true;
    if (step_toward(&a->anim->reader, a->reader ? 1 : 0, dt, a->reader ? 0.55f : 0.3f))
        moving = true;
    if (approach(&a->reader_text.offset, a->reader_text.target, dt))
        moving = true;
    if (approach(&a->reader_items.offset, a->reader_items.target, dt))
        moving = true;
    const bool updating = a->update->stage == UPDATE_CHECKING || update_window_visible(a);
    return moving || updating || a->editing != EDIT_NONE || a->picking || a->state == PREPARING || a->signing_in;
}
