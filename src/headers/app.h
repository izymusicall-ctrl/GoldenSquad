#ifndef GS_APP_H
#define GS_APP_H
#pragma once
#include  "fds.h"
#include "raylib.h"

#define NICK_LIMIT     16
#define RAM_DEFAULT    4096
#define RAM_MIN        2048
#define RAM_MAX        16384
#define RAM_STEP       512

#define BUILD_COUNT    4
#define NEWS_COUNT     2
#define WINDOW_W       1140
#define WINDOW_H       660
#define MIN_W          960
#define MIN_H          560
#define FONT_ATLAS     64
#define FPS            60
#define CURVE_SEGMENTS 10

#define ASSET_PATH_CAPACITY 4096






typedef struct {
  Font regular;
  Font bold;
  Texture2D canyon;
  Texture2D icons[BUILD_COUNT];
} Assets;

typedef struct
{
    const char *name;
    const char *version;
    const char *id;
} Build;
typedef struct
{
    const char *title;
    const char *category;
} NewsCard;

typedef enum
{
    READY,
    PREPARING,
    PREPARED,
    NEED_NICK
} LauncherState;


typedef struct {
    f32 margin;
    f32 gap;
    f32 pad;
    f32 small;
    f32 line;
    f32 accent;
    f32 radius;
    f32 titlebar;
    f32 sidebar;
    f32 footer;
    f32 input;
    f32 card;
    f32 news;
    f32 button;
    f32 play_width;
    f32 meta_width;
    f32 track;
    f32 thumb;
    f32 modal_width;
    f32 modal_height;
    f32 body;
    f32 caption;
    f32 heading;
    f32 display;
    Color bg, panel, glass, edge, ink, muted, gold, amber, shadow, error;
} Theme;

typedef struct {
  Rectangle window, title, side, hero, footer, nick, builds[BUILD_COUNT],
      news[NEWS_COUNT], badge, settings, play, progress, modal, slider, save;
} Layout;

typedef enum
{
    NONE,
    NICK,
    BUILD_FIRST,
    BUILD_LAST = BUILD_FIRST + BUILD_COUNT - 1,
    NEWS_FIRST,
    NEWS_LAST = NEWS_FIRST + NEWS_COUNT - 1,
    SETTINGS,
    PLAY,
    SLIDER,
    SAVE,
    CONTROL_COUNT
} Control;

typedef struct
{
    float hover[CONTROL_COUNT], press, ram;
} Animation;

typedef struct
{
    Assets assets;
    char nickname[NICK_LIMIT + 1];
    size_t selected;
    int ram, draft_ram;
    bool modal, editing, waiting;
    Control held;
    LauncherState state;
    float progress;
    double caret_epoch;
    Animation anim;
} App;


extern const Theme theme;

extern const char *icons[BUILD_COUNT];

extern const Build builds[BUILD_COUNT];
extern const NewsCard news[NEWS_COUNT];



bool app_init(App *app);
void app_shutdown(App *app);
bool app_update(App *app, const Layout *layout, float dt);
#endif
