// Windows implementation of platform.h. Must not include raylib.h: its
// CloseWindow, ShowCursor, DrawText and Rectangle clash with <windows.h>.
#include "../platform.h"

#define WIN32_LEAN_AND_MEAN
#include <objbase.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

static bool join_path(char *out, usize cap, const char *a, const char *b) {
  s32 n = snprintf(out, cap, "%s\\%s", a, b);
  return n > 0 && (usize)n < cap;
}


PickResult platform_pick_folder(const char *start, char *out, usize cap) {
  FDS_ASSERT(start && out && cap > 0,
             "Invalid arguments to platform_pick_folder()");
  fds_unused(start);

  // The dialog runs on the picker's own thread, which needs its own COM
  // apartment.
  HRESULT com =
      CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  if (FAILED(com))
    return PICK_UNAVAILABLE;

  BROWSEINFOW info = {0};
  info.lpszTitle = L"Choose where to install GoldenSquad";
  info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;

  PickResult pick = PICK_CANCELLED;
  PIDLIST_ABSOLUTE list = SHBrowseForFolderW(&info);
  if (list) {
    wchar_t path[MAX_PATH];
    if (SHGetPathFromIDListW(list, path)) {
      s32 n =
          WideCharToMultiByte(CP_UTF8, 0, path, -1, out, (s32)cap, NULL, NULL);
      if (n > 0)
        pick = PICK_CHOSEN;
    }
    CoTaskMemFree(list);
  }
  CoUninitialize();
  return pick;
}

bool platform_data_dir(char *out, usize cap) {
  FDS_ASSERT(out && cap > 0, "Invalid arguments to platform_data_dir()");
  wchar_t appdata[MAX_PATH];
  if (FAILED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, SHGFP_TYPE_CURRENT,
                              appdata)))
    return false;
  char base[PATH_CAP];
  if (WideCharToMultiByte(CP_UTF8, 0, appdata, -1, base, (s32)sizeof(base),
                          NULL, NULL) <= 0)
    return false;
  return join_path(out, cap, base, ".goldensquad");
}

static wchar_t *widen(const char *utf8) {
  s32 n = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, NULL, 0);
  if (n <= 0)
    return NULL;
  wchar_t *wide = fds_alloc((usize)n * sizeof(wchar_t));
  MultiByteToWideChar(CP_UTF8, 0, utf8, -1, wide, n);
  return wide;
}

bool platform_executable_path(char *out, usize cap) {
  FDS_ASSERT(out && cap > 0, "Invalid arguments to platform_executable_path()");
  wchar_t path[MAX_PATH];
  DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH);
  if (n == 0 || n >= MAX_PATH)
    return false;
  return WideCharToMultiByte(CP_UTF8, 0, path, -1, out, (s32)cap, NULL, NULL) >
         0;
}

// Windows refuses to overwrite or delete a running executable but allows
// renaming it, so a busy target is moved aside to "<name>.old" first and
// removed on the next start by platform_cleanup_replaced().
bool platform_replace_file(const char *src, const char *dst) {
  FDS_ASSERT(src && dst, "Invalid arguments to platform_replace_file()");
  wchar_t *wsrc = widen(src), *wdst = widen(dst);
  bool ok = false;
  if (wsrc && wdst) {
    ok = MoveFileExW(wsrc, wdst, MOVEFILE_REPLACE_EXISTING) != 0;
    if (!ok) {
      char old[PATH_CAP];
      snprintf(old, sizeof(old), "%s.old", dst);
      wchar_t *wold = widen(old);
      ok = wold && MoveFileExW(wdst, wold, MOVEFILE_REPLACE_EXISTING) != 0 &&
           MoveFileExW(wsrc, wdst, MOVEFILE_REPLACE_EXISTING) != 0;
      fds_free(wold);
    }
  }
  if (!ok)
    fds_log(FERROR, "Could not move %s to %s (error %lu)", src, dst,
            GetLastError());
  fds_free(wsrc);
  fds_free(wdst);
  return ok;
}

void platform_cleanup_replaced(const char *dir) {
  FDS_ASSERT(dir, "Invalid arguments to platform_cleanup_replaced()");
  char pattern[PATH_CAP];
  snprintf(pattern, sizeof(pattern), "%s\\*.old", dir);
  wchar_t *wpattern = widen(pattern);
  if (!wpattern)
    return;
  WIN32_FIND_DATAW found;
  HANDLE find = FindFirstFileW(wpattern, &found);
  fds_free(wpattern);
  if (find == INVALID_HANDLE_VALUE)
    return;
  do {
    char name[PATH_CAP], path[PATH_CAP];
    if (WideCharToMultiByte(CP_UTF8, 0, found.cFileName, -1, name,
                            (s32)sizeof(name), NULL, NULL) > 0 &&
        join_path(path, sizeof(path), dir, name))
      fds_file_delete_force(path);
  } while (FindNextFileW(find, &found));
  FindClose(find);
}

bool platform_make_executable(const char *path) {
  FDS_ASSERT(path, "Invalid arguments to platform_make_executable()");
  return true;
}

bool platform_write_private_file(const char *path, const void *data,
                                 usize size) {
  FDS_ASSERT(path && (data || size == 0),
             "Invalid arguments to platform_write_private_file()");
  return fds_file_write_bytes(path, data, size);
}

// Appends `arg` quoted the way CommandLineToArgvW and the C runtime read it.
static void append_quoted(SB *line, const char *arg) {
  if (line->count > 0)
    sb_append_char(line, ' ');
  if (arg[0] && !strpbrk(arg, " \t\"")) {
    sb_append(line, arg);
    return;
  }
  sb_append_char(line, '"');
  for (const char *c = arg;; c++) {
    usize slashes = 0;
    while (*c == '\\') {
      slashes++;
      c++;
    }
    if (!*c) {
      for (usize i = 0; i < 2 * slashes; i++)
        sb_append_char(line, '\\');
      break;
    }
    usize count = *c == '"' ? 2 * slashes + 1 : slashes;
    for (usize i = 0; i < count; i++)
      sb_append_char(line, '\\');
    sb_append_char(line, *c);
  }
  sb_append_char(line, '"');
}

bool platform_spawn(const char *const *argv, const char *cwd,
                    const char *log_path, PlatformProcess *out) {
  FDS_ASSERT(argv && argv[0] && cwd && log_path && out,
             "Invalid arguments to platform_spawn()");
  SB line = sb_new();
  for (usize i = 0; argv[i]; i++)
    append_quoted(&line, argv[i]);
  wchar_t *wline = widen(sb_to_cstr(&line));
  wchar_t *wexe = widen(argv[0]);
  wchar_t *wcwd = widen(cwd);
  wchar_t *wlog = widen(log_path);
  sb_free(&line);

  bool ok = false;
  HANDLE output = INVALID_HANDLE_VALUE;
  if (wline && wexe && wcwd && wlog) {
    SECURITY_ATTRIBUTES inherit = {.nLength = sizeof(inherit),
                                   .bInheritHandle = TRUE};
    output = CreateFileW(wlog, GENERIC_WRITE, FILE_SHARE_READ, &inherit,
                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  }
  if (output != INVALID_HANDLE_VALUE) {
    STARTUPINFOW startup = {.cb = sizeof(startup),
                            .dwFlags = STARTF_USESTDHANDLES,
                            .hStdInput = NULL,
                            .hStdOutput = output,
                            .hStdError = output};
    PROCESS_INFORMATION process = {0};
    ok = CreateProcessW(wexe, wline, NULL, NULL, TRUE,
                        CREATE_NO_WINDOW | DETACHED_PROCESS, NULL, wcwd,
                        &startup, &process) != 0;
    if (ok) {
      CloseHandle(process.hThread);
      out->id = (s64)(intptr_t)process.hProcess;
    }
    CloseHandle(output);
  }
  if (!ok)
    fds_log(FERROR, "Could not start %s (error %lu)", argv[0], GetLastError());
  fds_free(wline);
  fds_free(wexe);
  fds_free(wcwd);
  fds_free(wlog);
  return ok;
}

bool platform_process_wait(PlatformProcess *process, s32 timeout_ms,
                           s32 *exit_code) {
  FDS_ASSERT(process && process->id && exit_code,
             "Invalid arguments to platform_process_wait()");
  HANDLE handle = (HANDLE)(intptr_t)process->id;
  if (WaitForSingleObject(handle, (DWORD)timeout_ms) == WAIT_TIMEOUT)
    return false;
  DWORD code = 0;
  *exit_code = GetExitCodeProcess(handle, &code) ? (s32)code : -1;
  CloseHandle(handle);
  process->id = 0;
  return true;
}

void platform_process_release(PlatformProcess *process) {
  FDS_ASSERT(process, "Invalid arguments to platform_process_release()");
  if (process->id)
    CloseHandle((HANDLE)(intptr_t)process->id);
  process->id = 0;
}

bool platform_relaunch(const char *executable) {
  FDS_ASSERT(executable, "Invalid arguments to platform_relaunch()");
  wchar_t *wexe = widen(executable);
  if (!wexe)
    return false;
  STARTUPINFOW startup = {.cb = sizeof(startup)};
  PROCESS_INFORMATION process = {0};
  bool ok = CreateProcessW(wexe, NULL, NULL, NULL, FALSE, 0, NULL, NULL,
                           &startup, &process) != 0;
  if (ok) {
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
  } else
    fds_log(FERROR, "Could not restart %s (error %lu)", executable,
            GetLastError());
  fds_free(wexe);
  return ok;
}
