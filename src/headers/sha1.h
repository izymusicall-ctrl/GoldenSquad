#ifndef GS_SHA1_H
#define GS_SHA1_H
#include "fds.h"

#define SHA1_HEX_SIZE 41 // 40 lowercase hex digits and '\0'

typedef struct
{
    u32 state[5];
    u64 length; // bytes hashed so far
    u8 block[64];
    usize used; // bytes waiting in `block`
} Sha1;

void sha1_begin(Sha1 *sha);
void sha1_update(Sha1 *sha, const void *data, usize size);
void sha1_end(Sha1 *sha, char out[SHA1_HEX_SIZE]);

// Hashes a whole file. False when it cannot be read.
bool sha1_file(const char *path, char out[SHA1_HEX_SIZE]);
#endif
