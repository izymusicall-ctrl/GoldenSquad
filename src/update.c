#include "app.h"
#include "theme.h"
#include "views.h"
#include "settings.h"
#include "folder_picker.h"
#include "updater.h"
#include <math.h>
#include <string.h>

// Controls belong to a layer; only the topmost open layer reacts. The splash
// has no controls: nothing reacts until its curtain has opened.
typedef enum
{
    LAYER_MAIN,
    LAYER_SETTINGS,
    LAYER_READER,
    LAYER_UPDATE,
    LAYER_SPLASH,
} UiLayer;

static UiLayer layer_of(Control c)
{
    if (c >= UPDATE_RETRY) return LAYER_UPDATE;
    if (c >= READER_CLOSE) return LAYER_READER;
    if (c >= SLIDER)       return LAYER_SETTINGS;
    return LAYER_MAIN;
}

// The update window covers everything once a newer version is on its way.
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
    default:
        return false;
    }
}

bool update_checked(const App *a)
{
    return a->update.stage != UPDATE_IDLE && a->update.stage != UPDATE_CHECKING;
}

static UiLayer top_layer(const App *a)
{
    if (a->splash || a->anim.open < 1) return LAYER_SPLASH;
    if (update_window_visible(a)) return LAYER_UPDATE;
    if (a->reader) return LAYER_READER;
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
        if (a->update.stage != UPDATE_FAILED)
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
        for (s32 i = 0; i < a->feed.count; i++)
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
    case LAYER_MAIN:
        break;
    }
    if (CheckCollisionPointRec(mouse, l->nick))
        return NICK;
    if (CheckCollisionPointRec(mouse, l->settings))
        return SETTINGS;
    if (CheckCollisionPointRec(mouse, l->play) && a->state != PREPARING)
        return PLAY;
    for (s32 i = 0; i < BUILD_COUNT; i++)
        if (CheckCollisionPointRec(mouse, l->builds[i]))
            return (Control)(BUILD_FIRST + i);
    for (s32 i = 0; i < NEWS_COUNT && i < a->feed.count; i++)
        if (CheckCollisionPointRec(mouse, l->news[i]))
            return (Control)(NEWS_FIRST + i);
    return NONE;
}

static bool nickname_char(s32 ch)
{
    return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_';
}

static bool path_char(s32 ch)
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
    FDS_ASSERT(index >= 0 && index < a->feed.count, "News index out of range");
    a->reader_item = index;
    // While the reader is still unfolding, hold the text back until it is open.
    a->reader_epoch = GetTime() + (a->anim.reader < 1 ? 0.45 * (f64)(1 - a->anim.reader) : 0);
    a->reader_text = (Scroll){0};
}

static void save_settings(App *a)
{
    FdsPath install_dir zeroe;
    if (!parse_install_path(sb_to_cstr(&a->draft_path_text), &install_dir))
    {
        a->settings_error = "Enter a valid absolute path";
        start_editing(a, EDIT_PATH);
        return;
    }

    char *dir = fds_path_format(&install_dir, FDS_PATH_NATIVE);
    if (!dir)
    {
        fds_path_free(&install_dir);
        a->settings_error = "Enter a valid absolute path";
        start_editing(a, EDIT_PATH);
        return;
    }

    if (fds_dir_create_all(dir) != 0)
    {
        a->settings_error = "Cannot create this folder, pick another one";
        fds_free(dir);
        fds_path_free(&install_dir);
        return;
    }

    fds_free(dir);
    fds_path_free(&a->install_dir);
    a->install_dir = install_dir;
    a->ram = a->draft_ram;
    a->modal = false;
    a->editing = EDIT_NONE;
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
    else if (c == SETTINGS)
    {
        a->modal = true;
        a->draft_ram = a->ram;
        a->settings_error = set_draft_path(a, &a->install_dir)
                                ? NULL
                                : "Could not load the install location";
        a->anim.ram = (f32)(a->ram - RAM_MIN) / (RAM_MAX - RAM_MIN);
    }
    else if (c == PATH)
    {
        a->settings_error = NULL;
        start_editing(a, EDIT_PATH);
    }
    else if (c == BROWSE)
    {
        a->settings_error = NULL;
        a->editing = EDIT_NONE;
        FdsPath path zeroe;
        if (!parse_install_path(sb_to_cstr(&a->draft_path_text), &path))
        {
            a->settings_error = "Enter a valid absolute path before browsing";
            return;
        }
        bool copied = set_draft_path(a, &path);
        fds_path_free(&path);
        if (!copied)
        {
            a->settings_error = "Could not load the install location";
            return;
        }
        a->picking = folder_picker_begin(&a->draft_dir);
    }
    else if (c == PATH_RESET)
    {
        a->settings_error = NULL;
        FdsPath path zeroe;
        if (!fds_path_user_config_dir(&path))
            a->settings_error = "No default folder on this system, enter one";
        else
        {
            if (!set_draft_path(a, &path))
                a->settings_error = "Could not load the default install location";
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
        a->state = a->nickname.items[0] ? PREPARING : NEED_NICK;
        if (a->state == NEED_NICK)
            start_editing(a, EDIT_NICK);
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
            a->settings_error = "The selected folder is not a valid absolute path";
        else
        {
            if (!set_draft_path(a, &path))
                a->settings_error = "Could not load the selected folder";
            fds_path_free(&path);
        }
    }
    if (result == PICK_UNAVAILABLE && a->modal)
    {
        a->settings_error = "No folder dialog found (install zenity or kdialog), so type the path instead";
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
    return step_toward(&a->anim.open, 1, dt, theme.splash_open);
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
        scroll_by(&a->reader_items, wheel, reader_items_height(a->feed.count), l->reader_list.height);
    else if (CheckCollisionPointRec(mouse, l->reader_body))
    {
        f32 content = news_article_height(&a->assets, &a->feed.items[a->reader_item], l->reader_body.width);
        scroll_by(&a->reader_text, wheel, content, l->reader_body.height);
    }
}

bool app_update(App *a, const Layout *l, f32 dt)
{
    Vector2 mouse = GetMousePosition();
    bool focused = IsWindowFocused();
    updater_poll(&a->update);
    Control hover = focused ? target_at(a, l, mouse) : NONE;
    poll_folder_picker(a);

    // Give the player a moment to read "Restarting" before the new version starts.
    if (a->update.stage == UPDATE_RESTART && !a->update_dismissed)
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
            if (hover == NICK)
                start_editing(a, EDIT_NICK);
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
        if (a->editing == EDIT_NICK && top_layer(a) == LAYER_MAIN)
            edit_text(a, &a->nickname, NICK_LIMIT, nickname_char);
        if (a->editing == EDIT_PATH && a->modal)
            edit_text(a, &a->draft_path_text, PATH_CAP - 1, path_char);
        update_reader_scroll(a, l, mouse);
    }
    if (a->state == PREPARING)
    {
        const f32 preview_seconds = 2.0f;
        a->progress = fminf(1, a->progress + dt / preview_seconds);
        if (a->progress >= 1)
            a->state = PREPARED;
    }

    // The logo coin only spins while the launcher has focus, so an unfocused
    // window can still fall back to event waiting and stay idle.
    // The splash coin keeps spinning even in the background: the splash is short.
    bool moving = update_splash(a, dt);
    if (focused || moving)
        a->anim.coin = fmodf(a->anim.coin + dt * theme.coin_speed, 2 * PI);
    moving = moving || focused;

    const UiLayer layer = top_layer(a);
    for (s32 i = 1; i < CONTROL_COUNT; i++)
    {
        if (layer_of((Control)i) != layer)
        {
            a->anim.hover[i] = 0;
            continue;
        }
        bool editing = (i == NICK && a->editing == EDIT_NICK) || (i == PATH && a->editing == EDIT_PATH);
        f32 target = (hover == (Control)i || editing) ? 1 : 0;
        if (approach(&a->anim.hover[i], target, dt))
            moving = true;
    }
    if (approach(&a->anim.press, a->held == PLAY ? 1 : 0, dt))
        moving = true;
    if (a->modal && approach(&a->anim.ram, (f32)(a->draft_ram - RAM_MIN) / (RAM_MAX - RAM_MIN), dt))
        moving = true;
    if (step_toward(&a->anim.reader, a->reader ? 1 : 0, dt, a->reader ? 0.55f : 0.3f))
        moving = true;
    if (approach(&a->reader_text.offset, a->reader_text.target, dt))
        moving = true;
    if (approach(&a->reader_items.offset, a->reader_items.target, dt))
        moving = true;
    const bool updating = a->update.stage == UPDATE_CHECKING || update_window_visible(a);
    return moving || updating || a->editing != EDIT_NONE || a->picking || a->state == PREPARING;
}
