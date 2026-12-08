// HTTP and HTTPS through the project's fds_ext_http.h: libcurl on Linux,
// WinINet on Windows. Kept in its own file because the Windows side pulls in
// <windows.h>, which must never meet raylib.h.
#define FDS_EXT_HTTP_IMPL
#include "fds_ext_http.h"
