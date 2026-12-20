// HTTP and HTTPS through the project's fds_ext_http.h: libcurl on Linux,
// WinINet on Windows. Kept in its own file because the Windows side pulls in
// <windows.h>, which must never meet raylib.h.
#define FDS_EXT_HTTP_IMPL
// Its switch over libcurl's error codes names the ones it tells apart and
// leaves the other ninety to `default`.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wswitch-enum"
#include "fds_ext_http.h"
#pragma GCC diagnostic pop
#include "net.h"
#include "version.h"
#include <stdio.h>
#include <stdlib.h>

#define CONNECT_TIMEOUT_MS 15000
#define FETCH_TIMEOUT_MS   60000

FdsHttpOptions net_options(void)
{
    FdsHttpOptions options = fds_http_options_default();
    options.user_agent = "GoldenSquad-Launcher/" LAUNCHER_VERSION;
    options.connect_timeout_ms = CONNECT_TIMEOUT_MS;
    return options;
}

const char *net_error(const FdsHttpResponse *response)
{
    FDS_ASSERT(response != NULL, "Response is NULL");
    return response->error[0] ? response->error : fds_http_result_string(response->result);
}

bool net_fetch(const char *url, usize max_size, void **data, usize *size, char *error, usize cap)
{
    FDS_ASSERT(url && data && size && error && cap > 0, "Invalid arguments to net_fetch()");
    *data = NULL;
    *size = 0;
    FdsHttpContext *http = fds_http_context_create();
    if (!http)
    {
        snprintf(error, cap, "Could not start a network connection");
        return false;
    }
    FdsHttpOptions options = net_options();
    options.timeout_ms = FETCH_TIMEOUT_MS;
    options.max_download_size = max_size;
    const FdsHttpResponse response = fds_http_download_mem(http, url, data, size, &options);
    fds_http_context_destroy(http);
    if (response.result == FDS_HTTP_OK)
        return true;
    snprintf(error, cap, "%s", net_error(&response));
    free(*data);
    *data = NULL;
    *size = 0;
    return false;
}
