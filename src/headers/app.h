#ifndef GS_APP_H
#define GS_APP_H
#pragma once
#include "fds.h"
#include "raylib.h"
#include "platforms/platform.h"

#define NICK_LIMIT     16
#define PASSWORD_LIMIT 128 // bytes of UTF-8
#define RAM_DEFAULT    4096
#define RAM_MIN        2048
#define RAM_MAX        16384
#define RAM_STEP       512

#define BUILD_COUNT    4
#define NEWS_COUNT     2
#define NEWS_MAX       64
#define WINDOW_W       1180
#define WINDOW_H       700
#define MIN_W          960
#define MIN_H          580
#define FONT_ATLAS     72
#define FPS            60
#define CURVE_SEGMENTS 10

#define ASSET_PATH_CAPACITY 4096

#define AUTH_SERVER_CAP 256 // "http://example.org:25566", see pack.h
#define AUTH_TOKEN_SIZE 65  // 64 hex characters and '\0'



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
    const char *id;   // folder of this build inside the install folder
    const char *icon; // NULL or missing file: build_card draws a fallback glyph
    const char *pack; // URL of the build's pack.json, NULL while it is not published
} Build;
// One file in assets/news. See README.md for the file format.
typedef struct
{
    char title[128];
    char category[64];
    char date[32];
    char *body; // owned, fds_alloc
} NewsItem;

typedef struct
{
    NewsItem items[NEWS_MAX];
    s32 count;
} NewsFeed;

// Smoothly animated scroll position of a list or text area.
typedef struct
{
    f32 offset, target;
} Scroll;

typedef enum
{
    UPDATE_IDLE,
    UPDATE_DISABLED,    // running from a development checkout, nothing to replace
    UPDATE_CHECKING,
    UPDATE_UP_TO_DATE,
    UPDATE_DOWNLOADING,
    UPDATE_UNPACKING,
    UPDATE_INSTALLING,
    UPDATE_RESTART,     // installed; the launcher restarts into the new version
    UPDATE_FAILED,
} UpdateStage;

// What the update window shows. The updater thread owns the original; the UI
// works on a copy taken every frame.
typedef struct
{
    UpdateStage stage;
    UpdateStage step;   // last stage reached before UPDATE_FAILED
    char latest[32];    // newest version on GitHub, empty until it is known
    char item[256];     // file being downloaded or installed
    s64 done, total;    // bytes while downloading, files while installing
    f64 speed;          // bytes per second while downloading
    char notes[4096];   // release notes from GitHub
    char error[256];
} UpdateStatus;

typedef enum
{
    TASK_IDLE,
    TASK_RUNNING,
    TASK_PLAYING, // the work started a game and waits for it to close
    TASK_DONE,
    TASK_FAILED,
} TaskState;

// Progress of background work such as preparing and starting a build. Like
// UpdateStatus, the worker owns the original and the UI reads a copy.
typedef struct
{
    TaskState state;
    char stage[64];  // the current step, for the player: "Downloading Minecraft"
    char item[256];  // file being checked or downloaded
    s64 done, total; // progress of the current step
    bool bytes;      // done and total count bytes rather than files
    char error[256];
} TaskStatus;

// A session on a build's account server (auth.h). The token stands in for
// the password; it is only good for `name` on `server`.
typedef struct
{
    char name[NICK_LIMIT + 1];
    char token[AUTH_TOKEN_SIZE];
    char server[AUTH_SERVER_CAP];
} Account;

typedef enum
{
    EDIT_NONE,
    EDIT_NICK,
    EDIT_PASSWORD,
    EDIT_REPEAT, // the password again, when creating an account
    EDIT_PATH,
} EditField;

typedef enum
{
    READY,
    PREPARING,     // installing or updating the selected build, then starting it
    PLAYING,       // the game runs and the launcher window is hidden until it closes
    NEED_PASSWORD, // the build's server has accounts and there is no session for this nickname
    UNAVAILABLE,   // the selected build has no published pack yet
    LAUNCH_FAILED, // TaskStatus.error says why
} LauncherState;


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
    Rectangle splash_coin, splash_title, splash_tagline, splash_progress, splash_status;
} Layout;

typedef enum
{
    NONE,
    NICK,    // the nickname in the top bar, opens the account window
    ACCOUNT, // "Sign in", or "Sign out" with a saved session
    BUILD_FIRST,
    BUILD_LAST = BUILD_FIRST + BUILD_COUNT - 1,
    NEWS_FIRST,
    NEWS_LAST = NEWS_FIRST + NEWS_COUNT - 1,
    SETTINGS,
    PLAY,
    // Settings window
    SLIDER,
    PATH,
    BROWSE,
    PATH_RESET,
    SAVE,
    // Account window
    ACCOUNT_CLOSE,
    ACCOUNT_LOGIN_TAB,
    ACCOUNT_REGISTER_TAB,
    ACCOUNT_NICK,
    ACCOUNT_PASSWORD,
    ACCOUNT_REPEAT,
    ACCOUNT_SUBMIT,
    // News reader
    READER_CLOSE,
    READER_ITEM_FIRST,
    READER_ITEM_LAST = READER_ITEM_FIRST + NEWS_MAX - 1,
    // Update window
    UPDATE_RETRY,
    UPDATE_SKIP,
    CONTROL_COUNT
} Control;

typedef struct
{
    f32 hover[CONTROL_COUNT], press, ram;
    f32 coin;   // spin angle of the logo coin, radians
    f32 reader; // 0 closed .. 1 fully unfolded news reader
    f32 open;   // 0 while the splash covers the launcher .. 1 once its curtain is open
    f32 open;   // 0 while the splash covers the launcher .. 1 once its curtain is open
} Animation;

typedef struct
{
    Assets assets;
    NewsFeed feed;
    SB nickname;
    SB password; // typed for the next sign-in, wiped once it succeeds; never saved
    Account account; // the saved session, empty name when there is none

    // Account window: signs in, or creates an account; Play then uses the session.
    bool account_window;
    bool signing_in;      // signin.h is asking the server
    bool account_offered; // it opened once at start for a player without a session
    bool registering;     // the "Create account" tab
    SB password_repeat;   // wiped like `password`
    char account_error[256];
    usize selected;
    s32 ram;
    FdsPath install_dir;

    // Settings window: edits a draft that only Save applies.
    bool modal, picking;
    s32 draft_ram;
    FdsPath draft_dir;
    SB draft_path_text;
    const char *settings_error;

    // News reader
    bool reader;
    s32 reader_item;
    f64 reader_epoch; // when the current item was opened, drives the text reveal
    Scroll reader_text, reader_items;

    // Splash: covers the launcher while it loads and checks for an update.
    bool splash;
    f64 splash_epoch; // when the splash appeared, drives its entrance

    // Splash: covers the launcher while it loads and checks for an update.
    bool splash;
    f64 splash_epoch; // when the splash appeared, drives its entrance

    // Self update
    UpdateStatus update;
    bool update_dismissed; // the player chose to keep this version for now
    bool restart;          // leave the main loop and start the new version
    f64 restart_at;

    EditField editing;
    bool waiting;
    Control held;
    LauncherState state;
    TaskStatus task;
    f32 progress;
    f64 caret_epoch;
    Animation anim;
} App;


extern const Theme theme;

extern const Build builds[BUILD_COUNT];



bool app_init(App *app);
void app_shutdown(App *app);
bool app_update(App *app, const Layout *layout, f32 dt);
// Whether the update window covers the launcher.
bool update_window_visible(const App *app);
// Whether the update check has an answer: up to date, updating, failed or off.
bool update_checked(const App *app);
// Whether the saved session belongs to the nickname being entered, so no
// password is needed.
bool app_signed_in(const App *app);
#endif
