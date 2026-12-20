#include "ui.h"
#include "assets.h"
#include <math.h>
#ifdef __linux__
#include "platforms/linux/linux.h"
#endif

// Sizes the window to the desktop it opens on (a small laptop screen cannot
// hold the default size), centers it there and only then shows it.
static void fit_window(void)
{
    const s32 monitor = GetCurrentMonitor();
    const Vector2 origin = GetMonitorPosition(monitor);
    Rectangle area = {origin.x, origin.y, (f32)GetMonitorWidth(monitor), (f32)GetMonitorHeight(monitor)};
#ifdef __linux__
    // Without the panels and docks of the desktop.
    LinuxWorkArea desktop;
    if (linux_get_work_area(&desktop))
    {
        const Rectangle usable = GetCollisionRec(
            area, (Rectangle){(f32)desktop.x, (f32)desktop.y, (f32)desktop.width, (f32)desktop.height});
        if (usable.width > 0 && usable.height > 0)
            area = usable;
    }
#endif
    if (area.width > 0 && area.height > 0)
    {
        const s32 width = (s32)fmaxf(MIN_W, fminf(WINDOW_W, area.width));
        const s32 height = (s32)fmaxf(MIN_H, fminf(WINDOW_H, area.height));
        SetWindowSize(width, height);
        SetWindowPosition((s32)(area.x + fmaxf(0, area.width - (f32)width) / 2),
                          (s32)(area.y + fmaxf(0, area.height - (f32)height) / 2));
    }
    SetWindowMinSize(MIN_W, MIN_H);
    ClearWindowState(FLAG_WINDOW_HIDDEN);
}

bool ui_open(Ui *ui)
{
    FDS_ASSERT(ui != NULL, "Ui is NULL");
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN);
    InitWindow(WINDOW_W, WINDOW_H, "GoldenSquad");
    if (!IsWindowReady())
        return false;
    fit_window();
    SetExitKey(KEY_NULL);
    SetTargetFPS(FPS);
    assets_load(&ui->assets);
    ui->splash = true;
    ui->splash_epoch = GetTime();
    return true;
}

void ui_close(Ui *ui)
{
    FDS_ASSERT(ui != NULL, "Ui is NULL");
    DisableEventWaiting();
    assets_unload(&ui->assets);
    CloseWindow();
}

bool ui_hidden_for_game(Ui *ui, const App *app)
{
    const bool playing = app->state == PLAYING;
    if (playing && !ui->hidden_for_game)
        SetWindowState(FLAG_WINDOW_HIDDEN);
    if (!playing && ui->hidden_for_game)
    {
        ClearWindowState(FLAG_WINDOW_HIDDEN);
        SetWindowFocused();
    }
    ui->hidden_for_game = playing;
    return playing;
}
