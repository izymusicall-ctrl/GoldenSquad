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


bool app_init(App *a)
{
    assets_locate();
    a->draft_ram = RAM_DEFAULT;
    a->ram =       RAM_DEFAULT;
    // Room for the longest password up front: a buffer that grows would leave
    // copies of it behind in freed memory.
    a->password = sb_new();
    a->draft_path_text = sb_new();
    a->password_repeat = sb_new();
    a->nickname =  sb_from_cstr("GoldenPlayer");
    sb_reserve(&a->password_repeat, PASSWORD_LIMIT + 1);
    sb_reserve(&a->password,        PASSWORD_LIMIT + 1);


    if (!settings_default_install_dir(&a->install_dir))
        fds_log(FWARN, "No default install folder, the player has to choose one");
    settings_load(a);
    
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN);
    InitWindow(WINDOW_W, WINDOW_H, "GoldenSquad");
    
    if (!IsWindowReady()) return false;
    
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
    auth_wipe(&a->account, sizeof(a->account));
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
        BeginDrawing();
        render(&a, &l, GetTime());
        DrawFPS(0, 0);
        EndDrawing();
    }

    app_shutdown(&a);
    if (a.restart && !updater_relaunch())
        return 1;
    fds_allocator_destroy(fds_allocator_current());
    return 0;
}
