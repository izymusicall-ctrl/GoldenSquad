#ifndef GS_NET_H
#define GS_NET_H
#include "fds.h"
#include "fds_ext_http.h"

// What every request of the launcher shares. The requests themselves go
// through fds_ext_http.h.

// The fds_ext_http defaults with the launcher's User-Agent, which GitHub's
// API insists on, and a connect timeout that fits a slow network.
FdsHttpOptions net_options(void);

// Why a request failed, for the player.
const char *net_error(const FdsHttpResponse *response);

// Downloads a document of at most `max_size` bytes into memory; free() `*data`
// after use. On failure nothing is allocated and `error` says why.
bool net_fetch(const char *url, usize max_size, void **data, usize *size, char *error, usize cap);
#endif
