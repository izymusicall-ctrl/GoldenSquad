// Windows implementation of platform.h. Must not include raylib.h: its
// CloseWindow, ShowCursor, DrawText and Rectangle clash with <windows.h>.
#include "../platform.h"

#define WIN32_LEAN_AND_MEAN
// Winsock before <windows.h>, which would otherwise pull in the old one.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <objbase.h>
#include <sddl.h>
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
      const bool aside =
          wold && MoveFileExW(wdst, wold, MOVEFILE_REPLACE_EXISTING) != 0;
      ok = aside && MoveFileExW(wsrc, wdst, MOVEFILE_REPLACE_EXISTING) != 0;
      // An antivirus still scanning `src` can refuse the second move: put the
      // old file back rather than leave no launcher at all.
      if (aside && !ok) {
        const DWORD error = GetLastError();
        if (!MoveFileExW(wold, wdst, MOVEFILE_REPLACE_EXISTING))
          fds_log(FERROR, "Could not restore %s from %s.old", dst, dst);
        SetLastError(error);
      }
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
  // Only the owner and SYSTEM may open it, whatever folder it is in (the
  // install folder can be anywhere, C:\Games or a synced folder). Windows
  // keeps the security of a file it overwrites, so the old one goes first.
  wchar_t *wpath = widen(path);
  if (!wpath)
    return false;
  DeleteFileW(wpath);
  PSECURITY_DESCRIPTOR descriptor = NULL;
  bool ok = ConvertStringSecurityDescriptorToSecurityDescriptorW(
                L"D:P(A;;FA;;;OW)(A;;FA;;;SY)", SDDL_REVISION_1, &descriptor,
                NULL) != 0;
  SECURITY_ATTRIBUTES security = {.nLength = sizeof(security),
                                  .lpSecurityDescriptor = descriptor};
  HANDLE file = ok ? CreateFileW(wpath, GENERIC_WRITE, 0, &security,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)
                   : INVALID_HANDLE_VALUE;
  ok = file != INVALID_HANDLE_VALUE;
  const u8 *bytes = data;
  while (ok && size > 0) {
    DWORD written = 0;
    const DWORD chunk = size > 0x40000000 ? 0x40000000 : (DWORD)size;
    ok = WriteFile(file, bytes, chunk, &written, NULL) != 0 && written > 0;
    bytes += written;
    size -= written;
  }
  if (file != INVALID_HANDLE_VALUE && !CloseHandle(file))
    ok = false;
  if (!ok)
    fds_log(FERROR, "Could not write %s (error %lu)", path, GetLastError());
  LocalFree(descriptor);
  fds_free(wpath);
  return ok;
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

static void send_probe(SOCKET sock, u32 address, u16 port, const char *probe) {
  struct sockaddr_in to = {0};
  to.sin_family = AF_INET;
  to.sin_port = htons(port);
  to.sin_addr.s_addr = address;
  // A network without a route just does not answer.
  (void)sendto(sock, probe, (int)strlen(probe), 0, (struct sockaddr *)&to,
               sizeof(to));
}

// Windows sends 255.255.255.255 out of one adapter only, so each network gets
// its own broadcast address too.
static void send_probe_to_networks(SOCKET sock, u16 port, const char *probe) {
  ULONG size = 16 * 1024;
  IP_ADAPTER_ADDRESSES *list = NULL;
  ULONG status = ERROR_BUFFER_OVERFLOW;
  for (s32 tries = 0; tries < 3 && status == ERROR_BUFFER_OVERFLOW; tries++) {
    free(list);
    list = malloc(size);
    if (!list)
      return;
    status = GetAdaptersAddresses(AF_INET,
                                  GAA_FLAG_SKIP_ANYCAST |
                                      GAA_FLAG_SKIP_MULTICAST |
                                      GAA_FLAG_SKIP_DNS_SERVER,
                                  NULL, list, &size);
  }
  if (status == NO_ERROR) {
    for (IP_ADAPTER_ADDRESSES *a = list; a; a = a->Next) {
      if (a->OperStatus != IfOperStatusUp)
        continue;
      for (IP_ADAPTER_UNICAST_ADDRESS *u = a->FirstUnicastAddress; u;
           u = u->Next) {
        const struct sockaddr_in *in =
            (const struct sockaddr_in *)u->Address.lpSockaddr;
        const u8 prefix = u->OnLinkPrefixLength;
        if (in->sin_family != AF_INET || prefix == 0 || prefix >= 31)
          continue;
        const u32 mask = htonl(0xFFFFFFFFu << (32 - prefix));
        send_probe(sock, in->sin_addr.s_addr | ~mask, port, probe);
      }
    }
  }
  free(list);
}

bool platform_lan_query(u16 port, const char *probe, s32 timeout_ms,
                        char *reply, usize cap, char host[16]) {
  FDS_ASSERT(port && probe && reply && cap > 1 && host,
             "Invalid arguments to platform_lan_query()");
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
    fds_log(FWARN, "Could not start Winsock");
    return false;
  }
  const SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (sock == INVALID_SOCKET) {
    fds_log(FWARN, "Could not open a UDP socket: %d", WSAGetLastError());
    WSACleanup();
    return false;
  }
  const BOOL on = TRUE;
  setsockopt(sock, SOL_SOCKET, SO_BROADCAST, (const char *)&on, sizeof(on));
  send_probe_to_networks(sock, port, probe);
  send_probe(sock, htonl(INADDR_BROADCAST), port, probe);
  send_probe(sock, htonl(INADDR_LOOPBACK), port, probe);

  bool found = false;
  const ULONGLONG deadline = GetTickCount64() + (ULONGLONG)timeout_ms;
  for (ULONGLONG now = GetTickCount64(); !found && now < deadline;
       now = GetTickCount64()) {
    const ULONGLONG left = deadline - now;
    fd_set ready;
    FD_ZERO(&ready);
    FD_SET(sock, &ready);
    struct timeval wait = {.tv_sec = (long)(left / 1000),
                           .tv_usec = (long)(left % 1000) * 1000};
    const int ready_count = select(0, &ready, NULL, NULL, &wait);
    if (ready_count < 0 && WSAGetLastError() == WSAEINTR)
      continue;
    if (ready_count <= 0)
      break;
    struct sockaddr_in from;
    int from_len = sizeof(from);
    const int n = recvfrom(sock, reply, (int)cap - 1, 0,
                           (struct sockaddr *)&from, &from_len);
    // An unreachable probe reports itself as a failed receive: keep waiting.
    if (n <= 0 || from.sin_family != AF_INET)
      continue;
    reply[n] = '\0';
    found = inet_ntop(AF_INET, &from.sin_addr, host, 16) != NULL;
  }
  closesocket(sock);
  WSACleanup();
  return found;
}

bool platform_is_link(const char *path) {
  FDS_ASSERT(path, "Invalid arguments to platform_is_link()");
  wchar_t *wpath = widen(path);
  const DWORD attributes = wpath ? GetFileAttributesW(wpath) : INVALID_FILE_ATTRIBUTES;
  fds_free(wpath);
  return attributes != INVALID_FILE_ATTRIBUTES &&
         (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
}

bool platform_make_private_folder(const char *path) {
  FDS_ASSERT(path, "Invalid arguments to platform_make_private_folder()");
  return true;
}
