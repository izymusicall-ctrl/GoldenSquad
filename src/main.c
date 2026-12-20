#include "app.h"
#include "assets.h"
#include "embedded.h"
#include "news.h"
#include "theme.h"
#include "ui.h"
#include "updater.h"
#include "views.h"
#include <math.h>

// The launcher is two halves that meet here: `app` knows and decides
// (app.h), `ui` shows it and listens to the mouse and keyboard (ui.h).
// Both are static: tens of kilobytes that have no business on the stack.
static App app;
static Ui ui;

static bool start(void)
{
    assets_locate();
    embedded_install();
    app_init(&app);
    if (!ui_open(&ui))
        return false;
    news_load(&app.feed, NEWS_DIR);
    updater_start(GetApplicationDirectory());
    return true;
}

static void stop(void)
{
    app_shutdown(&app);
    news_unload(&app.feed);
    ui_close(&ui);
}

// Draws only when something changes: an idle launcher sleeps until the next
// input event instead of redrawing the same picture sixty times a second.
static void wait_for_events(bool waiting)
{
    if (ui.waiting == waiting)
        return;
    if (waiting)
        EnableEventWaiting();
    else
        DisableEventWaiting();
    ui.waiting = waiting;
}

static void frame(void)
{
    const Layout layout = layout_make(GetScreenWidth(), GetScreenHeight());
    app_tick(&app);
    if (ui_hidden_for_game(&ui, &app))
    {
        // Minecraft is running: nothing to draw, only check on it now and then.
        WaitTime(0.25);
        PollInputEvents();
        return;
    }
    ui_input(&ui, &app, &layout);
    const bool moving = ui_animate(&ui, &app, fminf(GetFrameTime(), 0.05f));
    // The launcher is in view once the splash curtain has opened.
    if (!ui.splash && ui.anim.open >= 1)
        app_greet(&app);
    wait_for_events(!moving && !app_busy(&app));

    BeginDrawing();
    render(&ui, &app, &layout, GetTime());
    DrawFPS(0, 0);
    EndDrawing();
}

int main(void)
{
    if (!start())
        return 1;
    while (!WindowShouldClose() && !app.restart)
        frame();
    stop();

    const bool relaunched = !app.restart || updater_relaunch();
    fds_thread_cleanup();
    fds_allocator_destroy(fds_allocator_current());
    return relaunched ? 0 : 1;
}
