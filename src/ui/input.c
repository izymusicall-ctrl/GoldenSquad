#include "ui.h"
#include "settings_window.h"
#include "theme.h"
#include "views.h"
#include <math.h>
#include <stddef.h>

// Mouse and keyboard. This file only finds out what the player pointed at or
// pressed; what that does is decided in app.h.

// Hit testing
// ================================================================================================================

// A control and where it is: the offset of its Rectangle inside Layout.
typedef struct
{
    Control control;
    usize rect;
} Target;

#define TARGET(control, field) {control, offsetof(Layout, field)}

static const Target main_targets[] = {
    TARGET(NICK, nick),
    TARGET(ACCOUNT, account),
    TARGET(SETTINGS, settings),
    TARGET(PLAY, play),
};
static const Target settings_targets[] = {
    TARGET(PATH, path),
    TARGET(BROWSE, browse),
    TARGET(PATH_RESET, path_reset),
    TARGET(SAVE, save),
};
static const Target account_targets[] = {
    TARGET(ACCOUNT_CLOSE, account_close),
    TARGET(ACCOUNT_LOGIN_TAB, account_login_tab),
    TARGET(ACCOUNT_REGISTER_TAB, account_register_tab),
    TARGET(ACCOUNT_NICK, account_nick),
    TARGET(ACCOUNT_PASSWORD, account_password),
    TARGET(ACCOUNT_REPEAT, account_repeat),
    TARGET(ACCOUNT_SUBMIT, account_submit),
};
static const Target update_targets[] = {
    TARGET(UPDATE_RETRY, update_retry),
    TARGET(UPDATE_SKIP, update_skip),
};

// A control that does not react is not under the mouse either.
static bool over(const App *a, Vector2 mouse, Rectangle r, Control c)
{
    return CheckCollisionPointRec(mouse, r) && app_enabled(a, c);
}

static Control hit(const App *a, const Layout *l, Vector2 mouse, const Target *targets, usize count)
{
    for (usize i = 0; i < count; i++)
    {
        const Rectangle *r = (const Rectangle *)((const char *)l + targets[i].rect);
        if (over(a, mouse, *r, targets[i].control))
            return targets[i].control;
    }
    return NONE;
}

// A row of controls numbered from `first`, one per rectangle.
static Control hit_row(const App *a, Vector2 mouse, const Rectangle *rects, s32 count, Control first)
{
    for (s32 i = 0; i < count; i++)
        if (over(a, mouse, rects[i], (Control)(first + i)))
            return (Control)(first + i);
    return NONE;
}

static Control hit_main(const App *a, const Layout *l, Vector2 mouse)
{
    Control c = hit(a, l, mouse, main_targets, array_len(main_targets));
    if (c == NONE)
        c = hit_row(a, mouse, l->builds, BUILD_COUNT, BUILD_FIRST);
    if (c == NONE)
        c = hit_row(a, mouse, l->news, NEWS_COUNT, NEWS_FIRST);
    return c;
}

static Control hit_settings(const App *a, const Layout *l, Vector2 mouse)
{
    // The slider is easier to grab than it looks: its thumb sticks out.
    const Rectangle slider = {l->slider.x - theme.thumb, l->slider.y - theme.thumb, l->slider.width + 2 * theme.thumb,
                              l->slider.height + 2 * theme.thumb};
    if (over(a, mouse, slider, SLIDER))
        return SLIDER;
    return hit(a, l, mouse, settings_targets, array_len(settings_targets));
}

static Control hit_reader(const Ui *ui, const App *a, const Layout *l, Vector2 mouse)
{
    if (over(a, mouse, l->reader_close, READER_CLOSE))
        return READER_CLOSE;
    if (!CheckCollisionPointRec(mouse, l->reader_list))
        return NONE;
    for (s32 i = 0; i < a->feed.count; i++)
        if (over(a, mouse, reader_item_rect(l, i, ui->reader_items.offset), (Control)(READER_ITEM_FIRST + i)))
            return (Control)(READER_ITEM_FIRST + i);
    return NONE;
}

// The control of the topmost window under the mouse.
static Control target_at(const Ui *ui, const App *a, const Layout *l, Vector2 mouse)
{
    switch (app_window(a))
    {
    case WINDOW_MAIN:
        return hit_main(a, l, mouse);
    case WINDOW_SETTINGS:
        return hit_settings(a, l, mouse);
    case WINDOW_ACCOUNT:
        return hit(a, l, mouse, account_targets, array_len(account_targets));
    case WINDOW_READER:
        return hit_reader(ui, a, l, mouse);
    case WINDOW_UPDATE:
        return hit(a, l, mouse, update_targets, array_len(update_targets));
    }
    return NONE;
}

// Mouse
// ================================================================================================================

// A press takes hold of a control and the release over the same control
// activates it, so a click can still be cancelled by moving away.
static void pointer_input(Ui *ui, App *a, const Layout *l, Vector2 mouse)
{
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        ui->held = ui->hover;
        // A press on a text field types into it; anywhere else leaves the field.
        app_edit(a, app_control_field(ui->hover));
    }
    if (ui->held == SLIDER)
        settings_window_set_ram(a, (mouse.x - l->slider.x) / l->slider.width);
    if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT))
    {
        if (ui->held == ui->hover)
            app_activate(a, ui->hover);
        ui->held = NONE;
    }
}

static void scroll_by(Scroll *s, f32 wheel, f32 content, f32 view)
{
    const f32 line = 3 * theme.reader_line;
    s->target = fminf(fmaxf(0, s->target - wheel * line), fmaxf(0, content - view));
}

static void wheel_input(Ui *ui, const App *a, const Layout *l, Vector2 mouse)
{
    const f32 wheel = GetMouseWheelMove();
    if (wheel == 0 || app_window(a) != WINDOW_READER)
        return;
    if (CheckCollisionPointRec(mouse, l->reader_list))
        scroll_by(&ui->reader_items, wheel, reader_items_height(a->feed.count), l->reader_list.height);
    else if (CheckCollisionPointRec(mouse, l->reader_body))
    {
        const f32 content = news_article_height(&ui->assets, &a->feed.items[a->reader_item], l->reader_body.width);
        scroll_by(&ui->reader_text, wheel, content, l->reader_body.height);
    }
}

// Keyboard
// ================================================================================================================

static void keyboard_input(Ui *ui, App *a)
{
    if (IsKeyPressed(KEY_TAB))
        app_next_field(a);

    bool edited = false;
    for (s32 ch = GetCharPressed(); ch; ch = GetCharPressed())
        edited |= app_type(a, ch);
    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))
        edited |= app_erase(a);
    // The caret stays lit while the player types.
    if (edited)
        ui->caret_epoch = GetTime();

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER))
        app_enter(a);
}

// Empties the queue of typed characters, so they do not land in a field later.
static void drop_typed(void)
{
    while (GetCharPressed())
        continue;
}

void ui_input(Ui *ui, App *a, const Layout *l)
{
    FDS_ASSERT(ui && a && l, "Invalid arguments to ui_input()");
    // Nothing reacts in the background, or until the splash curtain has opened.
    if (!IsWindowFocused() || ui->splash || ui->anim.open < 1)
    {
        ui->hover = NONE;
        ui->held = NONE;
        app_edit(a, EDIT_NONE);
        drop_typed();
        return;
    }

    const Vector2 mouse = GetMousePosition();
    ui->hover = target_at(ui, a, l, mouse);
    if (IsKeyPressed(KEY_ESCAPE))
    {
        app_escape(a);
        ui->held = NONE;
        ui->hover = NONE;
        return;
    }
    pointer_input(ui, a, l, mouse);
    keyboard_input(ui, a);
    wheel_input(ui, a, l, mouse);
}
