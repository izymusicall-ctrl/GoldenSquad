#include "app.h"
#include "theme.h"
#include "views.h"
#include "updater.h"
#include <math.h>

int main(void)
{
    App a zeroe;
    if (!app_init(&a))
        return 1;
    // FixedArena *arena = temp_arena_get();
    while (!WindowShouldClose() && !a.restart)
    {
        temp_arena_reset();
        Layout l = layout_make(GetScreenWidth(), GetScreenHeight());
        bool active = app_update(&a, &l, fminf(GetFrameTime(), 0.05f));
        if (IsWindowHidden())
        {
            // Minecraft is running: nothing to draw, only check on it now and then.
            WaitTime(0.25);
            PollInputEvents();
            continue;
        }
        const bool should_wait = !active;
        if (a.waiting != should_wait)
        {
            if (active)
                DisableEventWaiting();
            else
                EnableEventWaiting();
            a.waiting = should_wait;
        }
        ui_render_frame(&a, &l, GetTime());
    }

    app_shutdown(&a);
    if (a.restart && !updater_relaunch())
        return 1;
    fds_allocator_destroy(fds_allocator_current());
    return 0;
}
