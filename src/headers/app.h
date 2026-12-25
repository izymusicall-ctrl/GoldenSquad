#ifndef GS_APP_H
#define GS_APP_H
#include "fds.h"
#include "raylib.h"
#include "platforms/platform.h"

#define NICK_LIMIT     16
#define PASSWORD_LIMIT 128 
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
    char *stage;  // the current step, for the player: "Downloading Minecraft"
    char *item;  // file being checked or downloaded
    char *error;
    bool bytes;      // done and total count bytes rather than files
    s64 done, total; // progress of the current step
} TaskStatus;

// A session on a build's account server (auth.h). The token stands in for
// the password; it is only good for `name` on `server`.
typedef struct
{
    char name_data[NICK_LIMIT + 1];
    char token_data[AUTH_TOKEN_SIZE];
    char server_data[AUTH_SERVER_CAP];
    StrBuf name;
    StrBuf token;
    StrBuf server;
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

typedef struct
{
    FdsMutex lock;
    TaskStatus status; // guarded by lock
    s32 cancel;        // atomic
} Task;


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
    char *url;  // owned
    char *path; // owned: where the file goes
    s64 size;   // -1 when unknown
    char sha1[40]; // empty when unknown
    bool executable;
} Download;

typedef struct
{
    Download *items; // owned, fds_alloc
    usize count, capacity;
} Downloads;

typedef struct
{
    Downloads *list;
    const char *temp_dir;
    Task *task;
    s32 next;   // atomic: index of the next entry to fetch
    s32 failed; // atomic: set once any entry failed, the others stop
} Batch;

typedef struct
{
    Batch *batch;
    FdsThread thread;
    s64 reported; // bytes of the current file already added to the task
} Worker;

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
} Animation;

typedef struct
{
    bool account_window;
    bool signing_in;      // signin.h is asking the server
    bool account_offered; // it opened once at start for a player without a session
    bool registering;     // the "Create account" tab
    bool update_dismissed; // the player chose to keep this version for now
    bool restart;          // leave the main loop and start the new version
    bool waiting;
    bool splash;
    bool reader;
    bool modal;
    bool picking;
    
    s32 ram;
    s32 draft_ram;
    s32 reader_item;
    f32 progress;
    f64 splash_epoch; // when the splash appeared, drives its entrance
    f64 restart_at;
    f64 caret_epoch;
    f64 reader_epoch; // when the current item was opened, drives the text reveal
    // App-owned backing objects for the subsystem pointers below.
    UpdateStatus update_storage;
    TaskStatus task_storage;
    Account *account; // the saved session, empty name when there is none
    
    // Account window: signs in, or creates an account; Play then uses the session.
    SV settings_error;
    char nickname_storage[NICK_LIMIT + 1];
    StrBuf nickname;
    SB password; // typed for the next sign-in, wiped once it succeeds; never saved
    SB password_repeat;   // wiped like `password`
    SB account_error;
    SB draft_path_text;
    FdsPath install_dir;
    
    // Settings window: edits a draft that only Save applies.
    FdsPath draft_dir;
    
    // Self update
    UpdateStatus *update;
    
    EditField editing;
    Control held;
    LauncherState state;
    TaskStatus *task;
} AppState;

typedef struct 
{
    Animation *anim;
    
    usize selected;
    Assets *assets;
    NewsFeed *feed;
    // News reader
    Scroll reader_text, reader_items;
    Animation anim_storage;
    
    Assets assets_storage;
    NewsFeed feed_storage;
} UIState;

typedef struct
{
    const char *root;      // install folder
    const char *game_dir;  // the build's own folder
    const char *minecraft; // "1.21.1"
    const char *neoforge;  // "21.1.268"
    const char *player;    // nickname
    s32 ram_mb;
} GameSetup;


typedef enum
{
    GAME_ACCOUNT_NONE,
    GAME_ACCOUNT_SIGNED_IN,     // `account` is the session the game runs with
    GAME_ACCOUNT_NEED_PASSWORD, // no session the server accepts: sign in first (signin.h)
} GameAccountEvent;

typedef struct
{
    GameAccountEvent event;
    Account account;
} GameAccount;

typedef enum
{
    AUTH_OK,
    AUTH_REFUSED,     // the server said no; the message is the server's own
    AUTH_UNREACHABLE, // no answer, or one that makes no sense
} AuthResult;

typedef struct
{
    Task task;
    FdsThread thread;
    bool started; // thread exists and has not been joined
    char pack_url[1024];
    char root[PATH_CAP];
    char game_dir[PATH_CAP];
    char player[NICK_LIMIT + 1];
    Account *saved;                     // the launcher's session for `player`, if any
    s32 ram_mb;
    FdsMutex account_lock;
    GameAccount account; // guarded by account_lock, handed out by game_poll()
} Game;

extern const Theme theme;

extern const Build builds[BUILD_COUNT];




bool app_update(AppState *app, const Layout *layout, f32 dt);
// Whether the update window covers the launcher.
bool update_window_visible(const AppState *app);
// Whether the update check has an answer: up to date, updating, failed or off.
bool update_checked(const AppState *app);
// Whether the saved session belongs to the nickname being entered, so no
// password is needed.
bool app_signed_in(const AppState *app);
#endif
