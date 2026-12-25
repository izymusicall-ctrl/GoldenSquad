#ifndef GS_PLATFORM_H
#define GS_PLATFORM_H
// Operating system services the launcher needs. Each platform implements this
// interface in src/platforms/<os>/. Keep this header free of raylib and of
// <windows.h>: both declare names that clash with each other.
#include "fds.h"

#define PATH_CAP 1024

typedef enum
{
    PICK_IDLE,
    PICK_RUNNING,
    PICK_CHOSEN,
    PICK_CANCELLED,
    PICK_UNAVAILABLE,
} PickResult;


// Folder for the launcher's own data, where builds are installed unless the
// player picks another one: $XDG_DATA_HOME/goldensquad or
// ~/.local/share/goldensquad on Linux, %APPDATA%\.goldensquad on Windows.
// UTF-8. The folder may not exist yet.
bool platform_data_dir(char *out, usize cap);

// Full path of the running launcher executable.
bool platform_executable_path(char *out, usize cap);

// Moves `src` over `dst`, replacing it even when `dst` is the running
// executable. Both must be on the same disk.
bool platform_replace_file(const char *src, const char *dst);

// Removes what platform_replace_file() could not delete while the old
// launcher was running. Call once at startup.
void platform_cleanup_replaced(const char *dir);

// Starts `executable` in place of the current process. Call after the window
// is closed; on success it does not return on Linux, and the caller should
// exit right away on Windows.
bool platform_relaunch(const char *executable);

// Lets `path` run as a program. Nothing to do on Windows.
bool platform_make_executable(const char *path);

// Shows the system folder dialog and waits for it. Blocking: call it through
// folder_picker.h, which runs it off the UI thread. `out` receives UTF-8.
PickResult platform_pick_folder(const char *start, char *out, usize cap);
#endif
