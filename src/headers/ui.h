#ifndef GS_UI_H
#define GS_UI_H
#include "app.h"
#include "raylib.h"

// The launcher's face: what is on screen and how it moves. The state it shows
// is App (app.h), which knows nothing about any of this.
//
//   ui/input.c      mouse and keyboard -> calls into app.h
//   ui/animation.c  hover, scrolling, the splash curtain
//   ui/views.c      draws App through the widgets of ui/widgets.c
//   theme.c         sizes, colours and where everything sits

typedef struct {
  Font regular;
  Font bold;
  Texture2D canyon;
  Texture2D icons[BUILD_COUNT];
} Assets;

// Smoothly animated scroll position of a list or text area.
typedef struct
{
    f32 offset, target;
} Scroll;

typedef struct {
    f32 margin;
    f32 gap;
    f32 pad;
    f32 small;
    f32 line;
    f32 accent;
    f32 radius;
    f32 cut;
    f32 topbar;
    f32 dock;
    f32 input;
    f32 nick_width;
    f32 account_width;
    f32 icon_button;
    f32 news;
    f32 news_width;
    f32 play_width;
    f32 row;
    f32 track;
    f32 thumb;
    f32 modal_width;
    f32 modal_height;
    f32 account_window_width;
    f32 account_window_height;
    f32 reader_width;
    f32 reader_list;
    f32 reader_item;
    f32 reader_line;
    f32 update_width;
    f32 update_height;
    f32 body;
    f32 caption;
    f32 heading;
    f32 display;
    f32 coin;
    f32 coin_speed;
    f32 tracking;
    f32 splash_min;  // seconds the splash stays at least, so it never just flickers
    f32 splash_max;  // seconds it waits for the update check before giving up on it
    f32 splash_open; // seconds the curtain takes to open onto the launcher
    Color bg, panel, glass, edge, ink, muted, gold, amber, shadow, error, success;
} Theme;

typedef struct
{
    Rectangle window, topbar, brand, brand_status, avatar, nick, account, settings;
    Rectangle badge, coin, title, tagline, news[NEWS_COUNT];
    Rectangle dock, builds_header, builds[BUILD_COUNT], status, play;
    Rectangle modal, slider, path, browse, path_reset, settings_hint, save;
    Rectangle account_window, account_close, account_login_tab, account_register_tab, account_nick, account_password,
        account_repeat, account_hint, account_submit;
    Rectangle reader, reader_close, reader_list, reader_body;
    Rectangle update, update_coin, update_item, update_progress, update_notes, update_retry, update_skip;
    Rectangle splash_coin, splash_title, splash_tagline, splash_progress, splash_status;
} Layout;

typedef struct
{
    f32 hover[CONTROL_COUNT], press, ram;
    f32 coin;   // spin angle of the logo coin, radians
    f32 reader; // 0 closed .. 1 fully unfolded news reader
    f32 open;   // 0 while the splash covers the launcher .. 1 once its curtain is open
} Animation;

typedef struct
{
    Assets assets;
    Animation anim;
    Control hover; // under the mouse
    Control held;  // pressed and not yet released
    f64 caret_epoch; // when the caret last moved: it shows steadily right after

    // Splash: covers the launcher while it loads and checks for an update.
    bool splash;
    f64 splash_epoch; // when the splash appeared, drives its entrance

    // News reader
    f64 reader_epoch; // when the current item was opened, drives the text reveal
    Scroll reader_text, reader_items;

    bool hidden_for_game; // the window is hidden while Minecraft runs
    bool waiting;         // the main loop sleeps until the next input event

    // What App looked like on the last frame, to notice what changed.
    struct
    {
        EditField editing;
        bool modal, reader;
        s32 reader_item;
    } seen;
} Ui;

extern const Theme theme;

// Opens the window and loads the fonts and images. False without a window.
bool ui_open(Ui *ui);
void ui_close(Ui *ui);
// Hides the window while the game runs and brings it back afterwards. True
// while it is hidden: there is nothing to draw then.
bool ui_hidden_for_game(Ui *ui, const App *app);
// ui/input.c: turns this frame's mouse and keyboard input into calls on `app`.
void ui_input(Ui *ui, App *app, const Layout *layout);
// ui/animation.c: moves every animation one step. True while something still
// moves or blinks, so the next frame must be drawn without waiting for input.
bool ui_animate(Ui *ui, const App *app, f32 dt);
#endif
