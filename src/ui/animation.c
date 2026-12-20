#include "ui.h"
#include "theme.h"
#include <math.h>

// Everything that moves: hover glows, the slider, scrolling, the news reader
// unfolding and the splash curtain. Nothing here changes what the launcher
// does, only how it gets from one look to the next.

// Eases `value` toward `target`. True while it is still moving.
static bool approach(f32 *value, f32 target, f32 dt)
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
        const bool moved = *value != target;
        *value = target;
        return moved;
    }
    *value += target > *value ? step : -step;
    return true;
}

static f32 ram_fraction(s32 ram)
{
    return (f32)(ram - RAM_MIN) / (RAM_MAX - RAM_MIN);
}

// The splash stays until the update check has an answer, so a new version is
// found before the player starts clicking around, but never shorter than
// splash_min and never longer than splash_max: a slow network only keeps
// checking in the background, the top bar shows how it went.
static bool animate_splash(Ui *ui, const App *a, f32 dt)
{
    if (ui->splash)
    {
        const f64 shown = GetTime() - ui->splash_epoch;
        if (shown >= (f64)theme.splash_min && (update_checked(a) || shown >= (f64)theme.splash_max))
            ui->splash = false;
        return true;
    }
    return step_toward(&ui->anim.open, 1, dt, theme.splash_open);
}

// Starts what a change in the launcher sets off: a window that opens begins
// from its first frame, a new article from its top.
static void notice_changes(Ui *ui, const App *a)
{
    const f64 now = GetTime();
    if (a->editing != ui->seen.editing)
        ui->caret_epoch = now;
    // The slider shows the saved value at once instead of sliding to it.
    if (a->modal && !ui->seen.modal)
        ui->anim.ram = ram_fraction(a->draft_ram);
    if (a->reader && !ui->seen.reader)
        ui->reader_items = (Scroll){0};
    if (a->reader && (!ui->seen.reader || a->reader_item != ui->seen.reader_item))
    {
        // While the reader is still unfolding, hold the text back until it is open.
        ui->reader_epoch = now + (ui->anim.reader < 1 ? 0.45 * (f64)(1 - ui->anim.reader) : 0);
        ui->reader_text = (Scroll){0};
    }
    ui->seen.editing = a->editing;
    ui->seen.modal = a->modal;
    ui->seen.reader = a->reader;
    ui->seen.reader_item = a->reader_item;
}

bool ui_animate(Ui *ui, const App *a, f32 dt)
{
    FDS_ASSERT(ui && a, "Invalid arguments to ui_animate()");
    notice_changes(ui, a);

    // The splash coin spins even in the background: the splash is short. The
    // logo coin only spins while the launcher has focus, so an unfocused
    // window falls back to waiting for events and stays idle.
    const bool focused = IsWindowFocused();
    bool moving = animate_splash(ui, a, dt);
    if (focused || moving)
        ui->anim.coin = fmodf(ui->anim.coin + dt * theme.coin_speed, 2 * PI);
    moving = moving || focused;

    // A control glows under the mouse, and a text field while it is typed into.
    const AppWindow window = app_window(a);
    const Control typing = app_field_control(a->editing);
    for (s32 i = 1; i < CONTROL_COUNT; i++)
    {
        const Control c = (Control)i;
        if (app_window_of(c) != window)
            ui->anim.hover[i] = 0;
        else if (approach(&ui->anim.hover[i], c == ui->hover || c == typing ? 1 : 0, dt))
            moving = true;
    }
    moving |= approach(&ui->anim.press, ui->held == PLAY ? 1 : 0, dt);
    if (a->modal)
        moving |= approach(&ui->anim.ram, ram_fraction(a->draft_ram), dt);
    moving |= step_toward(&ui->anim.reader, a->reader ? 1 : 0, dt, a->reader ? 0.55f : 0.3f);
    moving |= approach(&ui->reader_text.offset, ui->reader_text.target, dt);
    moving |= approach(&ui->reader_items.offset, ui->reader_items.target, dt);
    // The caret blinks for as long as a field is being edited.
    return moving || a->editing != EDIT_NONE;
}
