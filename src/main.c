#include "app.h"
#include "theme.h"
#include "views.h"
// #include "updater.h"
#include <math.h>
#include "news.h"
#include "settings.h"
#include "folder_picker.h"
#include "game.h"
#include "auth.h"
#include "signin.h"
#include "assets.h"



int main(void)
{
    AppState a zeroe;
    UIState  ui zeroe;
    assets_locate();

    ui.assets = &ui.assets_storage;
    ui.feed =   &ui.feed_storage;
    ui.anim =   &ui.anim_storage;
    a.update = &a.update_storage;
    a.task =   &a.task_storage;
    
    a.nickname = STRBUF_ARRAY(a.nickname_storage);
    FDS_ASSERT(strbuf_set(&a.nickname, "GoldenPlayer"), "Default nickname does not fit its storage");
    
    account_init(&a.account);
    a.draft_ram = RAM_DEFAULT;
    a.ram =       RAM_DEFAULT;
    
    a.password_repeat = sb_new();
    a.draft_path_text = sb_new();
    a.password =        sb_new();
    
    a.splash = true;
    a.splash_epoch = GetTime();
    
    if (!settings_default_install_dir(&a.install_dir)) 
    {
        fds_log(FWARN, "No default install folder, the player has to choose one");
    }
    settings_load(&a);
    
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIDDEN);
    InitWindow(WINDOW_W, WINDOW_H, "GoldenSquad");

    if (!IsWindowReady())
        return 1;

    fit_initial_window();
    SetExitKey(KEY_NULL);
    SetTargetFPS(FPS);
    assets_load(ui.assets);
    news_load(ui.feed, NEWS_DIR);

    // updater_start(GetApplicationDirectory());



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

    if (a.restart && !updater_relaunch())
    {
        return 1;
    }

    //Disabling raylib things
    DisableEventWaiting();
    assets_unload(ui.assets);
    news_unload(ui.feed);
    CloseWindow();
    //Save settings 
    settings_save(&a);
    sb_free(&a.password);
    sb_free(&a.password_repeat);
    sb_free(&a.draft_path_text);
    
    account_clear(&a.account);
    
    fds_path_free(&a.install_dir);
    fds_path_free(&a.draft_dir);
    
    folder_picker_shutdown();
    game_shutdown();
    signin_shutdown();
    auth_shutdown();
    // updater_shutdown();
    
    //Fds things needs to be done at the end of program;
    temp_arena_destroy();
    fds_thread_cleanup();
    fds_allocator_destroy(fds_allocator_current());
    return 0;
}
