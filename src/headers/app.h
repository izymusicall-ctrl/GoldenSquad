#ifndef GS_APP_H
#define GS_APP_H
#pragma once
#include "fds.h"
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

// Everything the launcher knows and decides. Nothing in here draws or reads
// the mouse: src/ui/ shows this state and turns input into the calls below.
typedef struct
{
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

    // Self update
    UpdateStatus update;
    bool update_dismissed; // the player chose to keep this version for now
    bool restart;          // leave the main loop and start the new version
    f64 restart_at;        // fds_time_now() at which to do so, 0 until it is known

    EditField editing;
    LauncherState state;
    TaskStatus task;
    f32 progress; // of the current Play step, negative when its length is unknown
} App;

// The window that is open on top of the others and takes all the input.
typedef enum
{
    WINDOW_MAIN,
    WINDOW_SETTINGS,
    WINDOW_ACCOUNT,
    WINDOW_READER,
    WINDOW_UPDATE,
} AppWindow;

extern const Build builds[BUILD_COUNT];

// Sets the defaults and loads the saved settings.
void app_init(App *app);
// Stops the background work and frees what `app` holds.
void app_shutdown(App *app);
// Call every frame: takes in what the background work (the updater, Play,
// signing in, the folder dialog) reported since the last one.
void app_tick(App *app);
// Whether background work is under way, so its progress must keep being shown.
bool app_busy(const App *app);

AppWindow app_window(const App *app);
// The window `control` belongs to.
AppWindow app_window_of(Control control);
// Whether `control` reacts right now.
bool app_enabled(const App *app, Control control);
// What a click on `control` does.
void app_activate(App *app, Control control);
// Escape: leaves the text field, or else closes the topmost window.
void app_escape(App *app);
// Asks a player without a session to sign in, once, when the launcher shows.
void app_greet(App *app);

// Text fields. app_edit() moves the keyboard to `field`, or out of every
// field with EDIT_NONE. The others act on the field being edited and return
// whether its text changed.
void app_edit(App *app, EditField field);
// The control that shows `field`, NONE for EDIT_NONE; and the other way round.
Control app_field_control(EditField field);
EditField app_control_field(Control control);
bool app_type(App *app, s32 codepoint);
bool app_erase(App *app);
// Enter: sends the account window, or else leaves the field.
void app_enter(App *app);
// Tab: the next field of the account window.
void app_next_field(App *app);

// Whether the update window covers the launcher.
bool update_window_visible(const App *app);
// Whether the update check has an answer: up to date, updating, failed or off.
bool update_checked(const App *app);
// Whether the saved session belongs to the nickname being entered, so no
// password is needed.
bool app_signed_in(const App *app);
#endif
