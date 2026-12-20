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

// Lets only the current user into the folder `path`: mode 0700 on Linux.
// Nothing to do on Windows, where %APPDATA% belongs to the user already.
bool platform_make_private_folder(const char *path);

// Whether `path` is a symbolic link (or, on Windows, a junction or any other
// reparse point) rather than a real file or folder. Folder walks that delete
// files must not follow one: it leads outside the folder being cleaned.
bool platform_is_link(const char *path);

// Lets `path` run as a program. Nothing to do on Windows.
bool platform_make_executable(const char *path);

// Writes `size` bytes to `path`, replacing it, so that only the current user
// can read it: mode 0600 on Linux, an owner-only access list on Windows.
bool platform_write_private_file(const char *path, const void *data, usize size);

// A program started by platform_spawn(): its process id on Linux, its
// process handle on Windows.
typedef struct
{
    s64 id;
} PlatformProcess;

// Starts `argv[0]` with the arguments `argv` (NULL-terminated, UTF-8) in the
// folder `cwd`, writing its output to `log_path`, and does not wait for it.
// The program keeps running if the launcher exits first.
bool platform_spawn(const char *const *argv, const char *cwd, const char *log_path, PlatformProcess *out);

// Waits up to `timeout_ms` for the program to exit. Returns true once it has,
// with its exit code in `exit_code` (128 + the signal when a signal killed it
// on Linux), and releases `process`. Returns false while it still runs.
bool platform_process_wait(PlatformProcess *process, s32 timeout_ms, s32 *exit_code);

// Stops following the program without stopping it, and releases `process`.
void platform_process_release(PlatformProcess *process);

// Sends the datagram `probe` to UDP `port` as a broadcast on every local
// network (and to this computer), then waits up to `timeout_ms` for the first
// answer. On true `reply` holds it, NUL-terminated and cut to `cap - 1`
// bytes, and `host` the IPv4 address it came from ("192.168.0.12").
bool platform_lan_query(u16 port, const char *probe, s32 timeout_ms, char *reply, usize cap, char host[16]);

// Shows the system folder dialog and waits for it. Blocking: call it through
// folder_picker.h, which runs it off the UI thread. `out` receives UTF-8.
PickResult platform_pick_folder(const char *start, char *out, usize cap);
#endif
