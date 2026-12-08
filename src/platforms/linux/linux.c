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

bool platform_config_dir(char *out, usize cap)
{
    FDS_ASSERT(out && cap > 0, "Invalid arguments to platform_config_dir()");
    if (!xdg_dir(out, cap, "XDG_CONFIG_HOME", ".config"))
        return false;
    return fds_dir_create_all(out) == 0;
}

bool platform_default_install_dir(char *out, usize cap)
{
    FDS_ASSERT(out && cap > 0, "Invalid arguments to platform_default_install_dir()");
    return xdg_dir(out, cap, "XDG_DATA_HOME", ".local/share");
}

bool platform_normalize_dir(const char *in, char *out, usize cap)
{
    FDS_ASSERT(in && out && cap > 0, "Invalid arguments to platform_normalize_dir()");
    while (*in == ' ' || *in == '\t')
        in++;

    s32 n;
    if (in[0] == '~' && (in[1] == '/' || in[1] == '\0'))
    {
        const char *home = getenv("HOME");
        if (!home || home[0] != '/')
            return false;
        n = snprintf(out, cap, "%s%s", home, in + 1);
    }
    else
    {
        n = snprintf(out, cap, "%s", in);
    }
    if (n <= 0 || (usize)n >= cap || out[0] != '/')
        return false;

    usize len = (usize)n;
    while (len > 1 && (out[len - 1] == '/' || out[len - 1] == ' ' || out[len - 1] == '\t'))
        out[--len] = '\0';
    return true;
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

bool platform_relaunch(const char *executable)
{
    FDS_ASSERT(executable, "Invalid arguments to platform_relaunch()");
    char *const argv[] = {(char *)executable, NULL};
    execv(executable, argv);
    fds_log(FERROR, "Could not restart %s: %s", executable, strerror(errno));
    return false;
}
