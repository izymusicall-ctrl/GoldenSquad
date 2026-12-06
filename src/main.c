#include "app.h"
#include "theme.h"
#include "assets.h"
#include "views.h"
#include <math.h>
#ifdef __linux__
#include "platforms/linux/linux.h"
#endif
#define FDS_PROFILE_ENABLE
#define FDS_PROFILE_IMPLEMENTATION
#include "fds_profile.h"

bool app_init(App *a)
{
    *a = (App){
        .nickname =  "GoldenPlayer",
        .ram =       RAM_DEFAULT,
        .draft_ram = RAM_DEFAULT
    };
    
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN);
    InitWindow(WINDOW_W, WINDOW_H, "GoldenSquad");
    
    if (!IsWindowReady()) return false;
    
    fit_initial_window();
    
    SetExitKey(KEY_NULL);
    SetTargetFPS(FPS);
    assets_load(&a->assets);
    return true;
}
void app_shutdown(App *a)
{
    DisableEventWaiting();
    assets_unload(&a->assets);
    CloseWindow();
}
int main(void)
{
    FDS_PROFILE_INIT();
    FDS_PROFILE_BEGIN("Init program");
    App a;
    if (!app_init(&a))
        return 1;
    FDS_PROFILE_END();
    while (!WindowShouldClose())
    {
        FDS_PROFILE_BEGIN("Main loop");
        Layout l = layout_make(GetScreenWidth(), GetScreenHeight());
        bool active = app_update(&a, &l, fminf(GetFrameTime(), 0.05f));
        const bool should_wait = !active;
        if (a.waiting != should_wait)
        {
            if (active)
                DisableEventWaiting();
            else
                EnableEventWaiting();
            a.waiting = should_wait;
        }
        BeginDrawing();
        render(&a, &l, GetTime());
        DrawFPS(0, 0);
        EndDrawing();
        FDS_PROFILE_END();
    }

    FDS_PROFILE_DUMP("profile.txt");
    app_shutdown(&a);
    return 0;
}
