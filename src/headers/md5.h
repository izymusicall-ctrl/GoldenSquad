#ifndef GS_MD5_H
#define GS_MD5_H
#include "fds.h"

// MD5 as specified in RFC 1321, for name-based UUIDs. Not for anything that
// needs to resist tampering.
void md5(const void *data, usize size, u8 out[16]);
#endif
