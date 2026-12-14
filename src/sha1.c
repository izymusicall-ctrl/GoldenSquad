#include "sha1.h"
#include <string.h>

// SHA-1 as specified in FIPS 180-4. The pack lists files by SHA-1; it checks
// that a file is intact, it does not protect against a forged one.

static u32 rotl(u32 x, u32 n)
{
    return (x << n) | (x >> (32 - n));
}

static void sha1_block(Sha1 *sha, const u8 *block)
{
    u32 w[80];
    for (s32 i = 0; i < 16; i++)
        w[i] = (u32)block[4 * i] << 24 | (u32)block[4 * i + 1] << 16 | (u32)block[4 * i + 2] << 8 |
               (u32)block[4 * i + 3];
    for (s32 i = 16; i < 80; i++)
        w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

    u32 a = sha->state[0], b = sha->state[1], c = sha->state[2], d = sha->state[3], e = sha->state[4];
    for (s32 i = 0; i < 80; i++)
    {
        u32 f, k;
        if (i < 20)
        {
            f = (b & c) | (~b & d);
            k = 0x5A827999;
        }
        else if (i < 40)
        {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1;
        }
        else if (i < 60)
        {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDC;
        }
        else
        {
            f = b ^ c ^ d;
            k = 0xCA62C1D6;
        }
        u32 t = rotl(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotl(b, 30);
        b = a;
        a = t;
    }
    sha->state[0] += a;
    sha->state[1] += b;
    sha->state[2] += c;
    sha->state[3] += d;
    sha->state[4] += e;
}

void sha1_begin(Sha1 *sha)
{
    FDS_ASSERT(sha, "Invalid arguments to sha1_begin()");
    *sha = (Sha1){.state = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0}};
}

void sha1_update(Sha1 *sha, const void *data, usize size)
{
    FDS_ASSERT(sha && (data || size == 0), "Invalid arguments to sha1_update()");
    const u8 *bytes = data;
    sha->length += size;
    while (size > 0)
    {
        usize take = sizeof(sha->block) - sha->used;
        if (take > size)
            take = size;
        memcpy(sha->block + sha->used, bytes, take);
        sha->used += take;
        bytes += take;
        size -= take;
        if (sha->used == sizeof(sha->block))
        {
            sha1_block(sha, sha->block);
            sha->used = 0;
        }
    }
}

void sha1_end(Sha1 *sha, char out[SHA1_HEX_SIZE])
{
    FDS_ASSERT(sha && out, "Invalid arguments to sha1_end()");
    const u64 bits = sha->length * 8;
    const u8 one = 0x80, nothing = 0;
    sha1_update(sha, &one, 1);
    while (sha->used != 56)
        sha1_update(sha, &nothing, 1);
    u8 length[8];
    for (s32 i = 0; i < 8; i++)
        length[i] = (u8)(bits >> (56 - 8 * i));
    sha1_update(sha, length, sizeof(length));

    static const char hex[] = "0123456789abcdef";
    for (s32 i = 0; i < 20; i++)
    {
        u8 byte = (u8)(sha->state[i / 4] >> (24 - 8 * (i % 4)));
        out[2 * i] = hex[byte >> 4];
        out[2 * i + 1] = hex[byte & 15];
    }
    out[40] = '\0';
}

bool sha1_file(const char *path, char out[SHA1_HEX_SIZE])
{
    FDS_ASSERT(path && out, "Invalid arguments to sha1_file()");
    FdsFile file = fds_file_open(path, FDS_FILE_READ);
    if (!file.is_valid)
        return false;
    static FDS_THREAD_LOCAL u8 buffer[1 << 16];
    Sha1 sha;
    sha1_begin(&sha);
    for (usize n = fds_file_read(file, buffer, sizeof(buffer)); n > 0; n = fds_file_read(file, buffer, sizeof(buffer)))
        sha1_update(&sha, buffer, n);
    fds_file_close(&file);
    sha1_end(&sha, out);
    return true;
}
