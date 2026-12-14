// access() and getenv() beyond ISO C.
#define _POSIX_C_SOURCE 200809L
#include "linux.h"
#include "../platform.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>

static unsigned long *read_cardinals(Display *display, const char *name,
                                     long length, unsigned long *count) {
  const Atom property = XInternAtom(display, name, True);
  if (property == None) {
    return NULL;
  }

  Atom type;
  int format;
  unsigned long remaining;
  unsigned char *data = NULL;
  const int status = XGetWindowProperty(
      display, DefaultRootWindow(display), property, 0, length, False,
      XA_CARDINAL, &type, &format, count, &remaining, &data);
  if (status != Success || type != XA_CARDINAL || format != 32) {
    if (data != NULL) {
      XFree(data);
    }
    return NULL;
  }
  return (unsigned long *)data;
}

bool linux_get_work_area(LinuxWorkArea *area) {
  Display *display = XOpenDisplay(NULL);
  if (display == NULL) {
    return false;
  }

  unsigned long count = 0;
  unsigned long desktop = 0;
  unsigned long *current =
      read_cardinals(display, "_NET_CURRENT_DESKTOP", 1, &count);
  if (current != NULL) {
    if (count == 1) {
      desktop = current[0];
    }
    XFree(current);
  }

  bool found = false;
  if (desktop < UINT32_MAX / 4 && desktop < LONG_MAX / 4) {
    const unsigned long index = desktop * 4;
    unsigned long *work_areas =
        read_cardinals(display, "_NET_WORKAREA", (long)(index + 4), &count);
    if (work_areas != NULL) {
      if (count >= index + 4) {
        const unsigned long *entry = work_areas + index;
        if (entry[0] <= INT_MAX && entry[1] <= INT_MAX && entry[2] > 0 &&
            entry[2] <= INT_MAX && entry[3] > 0 && entry[3] <= INT_MAX) {
          *area = (LinuxWorkArea){(int)entry[0], (int)entry[1], (int)entry[2],
                                  (int)entry[3]};
          found = true;
        }
      }
      XFree(work_areas);
    }
  }

  XCloseDisplay(display);
  return found;
}

// Platform interface (platform.h)
// ================================================================================================================

static bool join_path(char *out, usize cap, const char *a, const char *b)
{
    s32 n = snprintf(out, cap, "%s/%s", a, b);
    return n > 0 && (usize)n < cap;
}

// $XDG_<kind>_HOME if set and absolute, otherwise $HOME/<fallback>.
static bool xdg_dir(char *out, usize cap, const char *xdg_var, const char *fallback)
{
    const char *xdg = getenv(xdg_var);
    if (xdg && xdg[0] == '/')
        return join_path(out, cap, xdg, "goldensquad");

    const char *home = getenv("HOME");
    if (!home || home[0] != '/')
        return false;
    char base[PATH_CAP];
    return join_path(base, sizeof(base), home, fallback) && join_path(out, cap, base, "goldensquad");
}

bool platform_data_dir(char *out, usize cap)
{
    FDS_ASSERT(out && cap > 0, "Invalid arguments to platform_data_dir()");
    return xdg_dir(out, cap, "XDG_DATA_HOME", ".local/share");
}


static bool find_program(const char *name)
{
    const char *path = getenv("PATH");
    if (!path)
        return false;
    char dir[PATH_CAP], candidate[PATH_CAP];
    while (*path)
    {
        usize len = strcspn(path, ":");
        if (len > 0 && len < sizeof(dir))
        {
            memcpy(dir, path, len);
            dir[len] = '\0';
            if (join_path(candidate, sizeof(candidate), dir, name) && access(candidate, X_OK) == 0)
                return true;
        }
        path += len;
        if (*path == ':')
            path++;
    }
    return false;
}

PickResult platform_pick_folder(const char *start, char *out, usize cap)
{
    FDS_ASSERT(start && out && cap > 0, "Invalid arguments to platform_pick_folder()");
    const char *title = "Choose where to install GoldenSquad";
    char start_dir[PATH_CAP];
    s32 n = snprintf(start_dir, sizeof(start_dir), "%s/", start);
    if (n <= 0 || (usize)n >= sizeof(start_dir))
        start_dir[0] = '\0';

    // GTK desktops usually ship zenity, KDE ships kdialog.
    FdsCmd cmd zeroe;
    if (find_program("zenity"))
        sa_pushm(&cmd, "zenity", "--file-selection", "--directory", "--title", title, "--filename", start_dir);
    else if (find_program("kdialog"))
        sa_pushm(&cmd, "kdialog", "--title", title, "--getexistingdirectory", start);
    else if (find_program("yad"))
        sa_pushm(&cmd, "yad", "--file", "--directory", "--title", title, "--filename", start_dir);
    else
        return PICK_UNAVAILABLE;

    fds_cmd_result result = fds_cmd_run_sa(&cmd);
    sa_free(&cmd);

    PickResult pick = PICK_CANCELLED;
    if (result.exit_code == 0 && result.stdout_len > 0)
    {
        usize len = result.stdout_len;
        while (len > 0 && (result.stdout_data[len - 1] == '\n' || result.stdout_data[len - 1] == '\r'))
            len--;
        if (len > 0 && len < cap)
        {
            memcpy(out, result.stdout_data, len);
            out[len] = '\0';
            pick = PICK_CHOSEN;
        }
    }
    fds_cmd_result_free(&result);
    return pick;
}

bool platform_executable_path(char *out, usize cap)
{
    FDS_ASSERT(out && cap > 0, "Invalid arguments to platform_executable_path()");
    ssize_t n = readlink("/proc/self/exe", out, cap - 1);
    if (n <= 0 || (usize)n >= cap - 1)
        return false;
    out[n] = '\0';
    return true;
}

// rename() swaps the directory entry atomically; a running executable keeps
// its old inode alive until it exits, so replacing it is safe.
bool platform_replace_file(const char *src, const char *dst)
{
    FDS_ASSERT(src && dst, "Invalid arguments to platform_replace_file()");
    if (rename(src, dst) == 0)
        return true;
    fds_log(FERROR, "Could not move %s to %s: %s", src, dst, strerror(errno));
    return false;
}

void platform_cleanup_replaced(const char *dir)
{
    fds_unused(dir);
}

bool platform_make_executable(const char *path)
{
    FDS_ASSERT(path, "Invalid arguments to platform_make_executable()");
    return chmod(path, 0755) == 0;
}

// O_CREAT's mode only applies to a new file; fchmod() also narrows one that
// already exists with wider permissions.
bool platform_write_private_file(const char *path, const void *data, usize size)
{
    FDS_ASSERT(path && (data || size == 0), "Invalid arguments to platform_write_private_file()");
    s32 fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0)
    {
        fds_log(FERROR, "Could not open %s: %s", path, strerror(errno));
        return false;
    }
    bool ok = fchmod(fd, 0600) == 0;
    const u8 *bytes = data;
    for (usize done = 0; ok && done < size;)
    {
        ssize_t n = write(fd, bytes + done, size - done);
        if (n < 0 && errno == EINTR)
            continue;
        ok = n > 0;
        if (ok)
            done += (usize)n;
    }
    if (!ok)
        fds_log(FERROR, "Could not write %s: %s", path, strerror(errno));
    return close(fd) == 0 && ok;
}

// The game gets a session of its own, so closing the launcher's terminal
// does not take it down. Its child reports a failed exec through a pipe that a
// successful exec closes unwritten.
bool platform_spawn(const char *const *argv, const char *cwd, const char *log_path, PlatformProcess *out)
{
    FDS_ASSERT(argv && argv[0] && cwd && log_path && out, "Invalid arguments to platform_spawn()");
    s32 output = open(log_path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (output < 0)
    {
        fds_log(FERROR, "Could not open %s: %s", log_path, strerror(errno));
        return false;
    }
    s32 report[2];
    if (pipe(report) != 0 || fcntl(report[0], F_SETFD, FD_CLOEXEC) != 0 || fcntl(report[1], F_SETFD, FD_CLOEXEC) != 0)
    {
        close(output);
        fds_log(FERROR, "Could not start %s: %s", argv[0], strerror(errno));
        return false;
    }

    pid_t child = fork();
    if (child == 0)
    {
        setsid();
        s32 input = open("/dev/null", O_RDONLY);
        if (chdir(cwd) == 0 && input >= 0 && dup2(input, 0) >= 0 && dup2(output, 1) >= 0 && dup2(output, 2) >= 0)
            execv(argv[0], (char *const *)argv);
        s32 error = errno;
        if (write(report[1], &error, sizeof(error)) < 0)
            _exit(127);
        _exit(127);
    }
    s32 error = child < 0 ? errno : 0;
    close(output);
    close(report[1]);
    // read() returns once every copy of the write end is closed: by exec, or by exit.
    if (child > 0 && read(report[0], &error, sizeof(error)) == (ssize_t)sizeof(error))
        waitpid(child, NULL, 0);
    close(report[0]);
    if (child < 0 || error != 0)
    {
        fds_log(FERROR, "Could not start %s: %s", argv[0], strerror(error));
        return false;
    }
    out->id = child;
    return true;
}

bool platform_process_wait(PlatformProcess *process, s32 timeout_ms, s32 *exit_code)
{
    FDS_ASSERT(process && process->id > 0 && exit_code, "Invalid arguments to platform_process_wait()");
    for (s32 waited = 0;; waited += 50)
    {
        s32 status = 0;
        const pid_t result = waitpid((pid_t)process->id, &status, WNOHANG);
        if (result == (pid_t)process->id || (result < 0 && errno != EINTR))
        {
            *exit_code = result < 0 ? -1 : WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
            process->id = 0;
            return true;
        }
        if (waited >= timeout_ms)
            return false;
        fds_sleep_ms(50);
    }
}

void platform_process_release(PlatformProcess *process)
{
    FDS_ASSERT(process, "Invalid arguments to platform_process_release()");
    // Nothing to free: init adopts the game once the launcher exits.
    process->id = 0;
}

bool platform_relaunch(const char *executable)
{
    FDS_ASSERT(executable, "Invalid arguments to platform_relaunch()");
    char *const argv[] = {(char *)executable, NULL};
    execv(executable, argv);
    fds_log(FERROR, "Could not restart %s: %s", executable, strerror(errno));
    return false;
}
