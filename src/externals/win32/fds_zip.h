/*
 * fds_zip.h — Pure C11 ZIP / JAR / DEFLATE / zlib Replacement for miniz (fds.h)
 *
 * Clean-room, single-header implementation built directly on fds.h primitives
 * (FDS_CHECKSUM_CRC32, FDS_CHECKSUM_ADLER32, fds_read_entire_file, SB, SV):
 *   - RFC 1951 DEFLATE Inflate (stored, fixed Huffman, dynamic Huffman)
 *   - RFC 1951 DEFLATE Deflate (LZ77 + fixed Huffman, stored fallback)
 *   - RFC 1950 zlib compress / decompress (verified with FDS Adler-32)
 *   - PKZIP / JAR archive reader (EOCD + Central Directory + Local Header)
 *   - PKZIP / JAR archive writer (standard ZIP readable by Java / Python / unzip)
 *   - Zip-Slip path traversal protection during extraction
 *
 * Designed for Minecraft launchers (extracting .jar natives, reading mod
 * manifests directly from archives, packing backups/modpacks) with zero
 * third-party dependencies.
 *
 * Usage:
 *   #define NO_FAKEMAIN
 *   #define FDS_IMPL
 *   #include "fds.h"
 *   #define FDS_ZIP_IMPLEMENTATION
 *   #include "fds_zip.h"
 */

#ifndef FDS_ZIP_H
#define FDS_ZIP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    FDS_ZIP_OK = 0,
    FDS_ZIP_ERR_INVALID,
    FDS_ZIP_ERR_IO,
    FDS_ZIP_ERR_NOMEM,
    FDS_ZIP_ERR_FORMAT,
    FDS_ZIP_ERR_CORRUPT,
    FDS_ZIP_ERR_UNSUPPORTED,
    FDS_ZIP_ERR_NOT_FOUND,
    FDS_ZIP_ERR_PATH_UNSAFE
} FdsZipStatus;

typedef struct
{
    char *name;
    u16 method;           /* 0 = stored, 8 = deflate */
    u32 crc32;
    u32 comp_size;
    u32 uncomp_size;
    u32 local_header_off;
    bool is_dir;
} FdsZipEntry;

typedef struct FdsZipReader FdsZipReader;
typedef struct FdsZipWriter FdsZipWriter;

/* ---------- Raw DEFLATE (RFC 1951) ---------- */
FdsZipStatus fds_deflate_decompress(const u8 *src, usize src_len, SB *out_sb);
FdsZipStatus fds_deflate_compress(const u8 *src, usize src_len, SB *out_sb);

/* ---------- zlib wrapper (RFC 1950 + FDS Adler-32) ---------- */
FdsZipStatus fds_zlib_decompress(const u8 *src, usize src_len, SB *out_sb);
FdsZipStatus fds_zlib_compress(const u8 *src, usize src_len, SB *out_sb);

/* ---------- ZIP / JAR Archive Reader ---------- */
FdsZipReader *fds_zip_open_mem(const void *data, usize len, FdsZipStatus *out_status);
FdsZipReader *fds_zip_open_file(const char *filepath, FdsZipStatus *out_status);
void fds_zip_close(FdsZipReader *zr);

usize fds_zip_count(const FdsZipReader *zr);
const FdsZipEntry *fds_zip_get_entry(const FdsZipReader *zr, usize index);
s64 fds_zip_find(const FdsZipReader *zr, const char *name);

/* Extract entry bytes into `out_sb` (verifies FDS CRC32). */
FdsZipStatus fds_zip_extract_mem(const FdsZipReader *zr, usize index, SB *out_sb);
FdsZipStatus fds_zip_extract_to_file(const FdsZipReader *zr, usize index, const char *out_path);

/* Extract all entries into `dest_dir` with Zip-Slip path traversal checks. */
FdsZipStatus fds_zip_extract_all(const FdsZipReader *zr, const char *dest_dir);

/* ---------- ZIP / JAR Archive Writer ---------- */
FdsZipWriter *fds_zip_writer_create(void);
void fds_zip_writer_free(FdsZipWriter *zw);

FdsZipStatus fds_zip_writer_add_mem(FdsZipWriter *zw,
                                    const char *entry_name,
                                    const void *data,
                                    usize len,
                                    bool compress);
FdsZipStatus fds_zip_writer_add_file(FdsZipWriter *zw,
                                     const char *entry_name,
                                     const char *filepath,
                                     bool compress);
FdsZipStatus fds_zip_writer_finish_mem(FdsZipWriter *zw, SB *out_sb);
FdsZipStatus fds_zip_writer_save(FdsZipWriter *zw, const char *filepath);

#ifdef __cplusplus
}
#endif

/* ========================================================================= */
/*                           IMPLEMENTATION                                  */
/* ========================================================================= */

#ifdef FDS_ZIP_IMPLEMENTATION
#ifndef FDS_ZIP_IMPL_GUARD
#define FDS_ZIP_IMPL_GUARD

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <direct.h>
#define fds_zp_mkdir(p) _mkdir(p)
#else
#include <sys/types.h>
#define fds_zp_mkdir(p) mkdir((p), 0755)
#endif

/* ---------- Little-endian helpers ---------- */

static u16 fds_zp_rd16(const u8 *p)
{
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static u32 fds_zp_rd32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void fds_zp_wr16(SB *sb, u16 v)
{
    u8 b[2] = { (u8)(v & 0xFF), (u8)((v >> 8) & 0xFF) };
    sb_append_n(sb, (const char *)b, 2);
}

static void fds_zp_wr32(SB *sb, u32 v)
{
    u8 b[4] = {
        (u8)(v & 0xFF), (u8)((v >> 8) & 0xFF),
        (u8)((v >> 16) & 0xFF), (u8)((v >> 24) & 0xFF)
    };
    sb_append_n(sb, (const char *)b, 4);
}

static char *fds_zp_strndup(const char *s, usize n)
{
    char *p = (char *)malloc(n + 1);
    if (!p) return NULL;
    if (n) memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static u32 fds_zp_crc32(const void *data, usize len)
{
    u32 crc = 0;
    fds_checksum_compute(FDS_CHECKSUM_CRC32, data, len, &crc);
    return crc;
}

static u32 fds_zp_adler32(const void *data, usize len)
{
    u32 a = 0;
    fds_checksum_compute(FDS_CHECKSUM_ADLER32, data, len, &a);
    return a;
}

/* ========================================================================= */
/*                     RFC 1951 DEFLATE INFLATE (DECODER)                    */
/* ========================================================================= */

typedef struct
{
    const u8 *src;
    usize len;
    usize byte_pos;
    u64 bit_buf;
    int bit_cnt;
} FdsZpBitReader;

static void fds_zp_br_fill(FdsZpBitReader *br)
{
    while (br->bit_cnt <= 56 && br->byte_pos < br->len)
    {
        br->bit_buf |= (u64)br->src[br->byte_pos++] << br->bit_cnt;
        br->bit_cnt += 8;
    }
}

static bool fds_zp_br_read(FdsZpBitReader *br, int n, u32 *out)
{
    if (n == 0) { *out = 0; return true; }
    fds_zp_br_fill(br);
    if (br->bit_cnt < n) return false;
    *out = (u32)(br->bit_buf & ((1ULL << n) - 1ULL));
    br->bit_buf >>= n;
    br->bit_cnt -= n;
    return true;
}

static void fds_zp_br_align_byte(FdsZpBitReader *br)
{
    int drop = br->bit_cnt & 7;
    if (drop > 0)
    {
        br->bit_buf >>= drop;
        br->bit_cnt -= drop;
    }
}

static bool fds_zp_br_read_bytes(FdsZpBitReader *br, usize n, u8 *out)
{
    fds_zp_br_align_byte(br);
    for (usize i = 0; i < n; i++)
    {
        if (br->bit_cnt >= 8)
        {
            out[i] = (u8)(br->bit_buf & 0xFF);
            br->bit_buf >>= 8;
            br->bit_cnt -= 8;
        }
        else if (br->byte_pos < br->len)
        {
            out[i] = br->src[br->byte_pos++];
        }
        else
        {
            return false;
        }
    }
    return true;
}

#define FDS_ZP_MAXBITS 15

typedef struct
{
    s16 count[FDS_ZP_MAXBITS + 1];
    s16 symbol[320];
    int max_sym;
} FdsZpHuff;

static bool fds_zp_huff_build(FdsZpHuff *h, const u8 *lengths, int num_syms)
{
    memset(h->count, 0, sizeof(h->count));
    h->max_sym = num_syms;

    for (int i = 0; i < num_syms; i++)
    {
        if (lengths[i] > FDS_ZP_MAXBITS) return false;
        h->count[lengths[i]]++;
    }
    if (h->count[0] == num_syms) return true; /* Empty tree is valid (e.g. unused dist) */

    int left = 1;
    for (int len = 1; len <= FDS_ZP_MAXBITS; len++)
    {
        left <<= 1;
        left -= h->count[len];
        if (left < 0) return false; /* Over-subscribed */
    }

    s16 offs[FDS_ZP_MAXBITS + 1];
    offs[1] = 0;
    for (int len = 1; len < FDS_ZP_MAXBITS; len++)
        offs[len + 1] = (s16)(offs[len] + h->count[len]);

    for (int sym = 0; sym < num_syms; sym++)
    {
        if (lengths[sym] != 0)
            h->symbol[offs[lengths[sym]]++] = (s16)sym;
    }
    return true;
}

static bool fds_zp_huff_decode(FdsZpBitReader *br, const FdsZpHuff *h, int *out_sym)
{
    int code = 0;
    int first = 0;
    int index = 0;
    for (int len = 1; len <= FDS_ZP_MAXBITS; len++)
    {
        u32 bit = 0;
        if (!fds_zp_br_read(br, 1, &bit)) return false;
        code |= (int)bit;
        int cnt = h->count[len];
        if (code - cnt < first)
        {
            *out_sym = h->symbol[index + (code - first)];
            return true;
        }
        index += cnt;
        first += cnt;
        first <<= 1;
        code <<= 1;
    }
    return false;
}

static const u16 fds_zp_len_base[29] = {
    3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
    35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258
};
static const u8 fds_zp_len_extra[29] = {
    0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
    3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0
};
static const u16 fds_zp_dist_base[30] = {
    1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
    8193, 12289, 16385, 24577
};
static const u8 fds_zp_dist_extra[30] = {
    0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
    7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13
};
static const u8 fds_zp_clen_order[19] = {
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
};

static FdsZipStatus fds_zp_decode_codes(FdsZpBitReader *br,
                                        const FdsZpHuff *lencode,
                                        const FdsZpHuff *distcode,
                                        SB *out)
{
    for (;;)
    {
        int sym = 0;
        if (!fds_zp_huff_decode(br, lencode, &sym)) return FDS_ZIP_ERR_CORRUPT;
        if (sym < 256)
        {
            u8 b = (u8)sym;
            sb_append_n(out, (const char *)&b, 1);
        }
        else if (sym == 256)
        {
            return FDS_ZIP_OK;
        }
        else
        {
            int lidx = sym - 257;
            if (lidx < 0 || lidx >= 29) return FDS_ZIP_ERR_CORRUPT;
            u32 lextra = 0;
            if (!fds_zp_br_read(br, fds_zp_len_extra[lidx], &lextra)) return FDS_ZIP_ERR_CORRUPT;
            usize length = (usize)fds_zp_len_base[lidx] + (usize)lextra;

            int dsym = 0;
            if (!fds_zp_huff_decode(br, distcode, &dsym)) return FDS_ZIP_ERR_CORRUPT;
            if (dsym < 0 || dsym >= 30) return FDS_ZIP_ERR_CORRUPT;
            u32 dextra = 0;
            if (!fds_zp_br_read(br, fds_zp_dist_extra[dsym], &dextra)) return FDS_ZIP_ERR_CORRUPT;
            usize dist = (usize)fds_zp_dist_base[dsym] + (usize)dextra;
            if (dist == 0 || dist > out->count) return FDS_ZIP_ERR_CORRUPT;

            sb_reserve_extra(out, length);
            for (usize i = 0; i < length; i++)
            {
                char ch = out->items[out->count - dist];
                sb_append_n(out, &ch, 1);
            }
        }
    }
}

FdsZipStatus fds_deflate_decompress(const u8 *src, usize src_len, SB *out_sb)
{
    if (!out_sb || (!src && src_len > 0)) return FDS_ZIP_ERR_INVALID;
    FdsZpBitReader br = { src, src_len, 0, 0, 0 };

    for (;;)
    {
        u32 bfinal = 0, btype = 0;
        if (!fds_zp_br_read(&br, 1, &bfinal)) return FDS_ZIP_ERR_CORRUPT;
        if (!fds_zp_br_read(&br, 2, &btype)) return FDS_ZIP_ERR_CORRUPT;

        if (btype == 0)
        {
            /* Stored block */
            u8 hdr[4];
            if (!fds_zp_br_read_bytes(&br, 4, hdr)) return FDS_ZIP_ERR_CORRUPT;
            u16 len = fds_zp_rd16(hdr);
            u16 nlen = fds_zp_rd16(hdr + 2);
            if (((u32)(len ^ nlen) & 0xFFFFu) != 0xFFFFu) return FDS_ZIP_ERR_CORRUPT;
            sb_reserve_extra(out_sb, len);
            u8 tmp[256];
            usize rem = len;
            while (rem > 0)
            {
                usize chunk = rem < sizeof(tmp) ? rem : sizeof(tmp);
                if (!fds_zp_br_read_bytes(&br, chunk, tmp)) return FDS_ZIP_ERR_CORRUPT;
                sb_append_n(out_sb, (const char *)tmp, chunk);
                rem -= chunk;
            }
        }
        else if (btype == 1)
        {
            /* Fixed Huffman block */
            u8 ll[288], dl[32];
            for (int i = 0; i <= 143; i++) ll[i] = 8;
            for (int i = 144; i <= 255; i++) ll[i] = 9;
            for (int i = 256; i <= 279; i++) ll[i] = 7;
            for (int i = 280; i <= 287; i++) ll[i] = 8;
            for (int i = 0; i < 32; i++) dl[i] = 5;

            FdsZpHuff lh, dh;
            if (!fds_zp_huff_build(&lh, ll, 288) || !fds_zp_huff_build(&dh, dl, 32))
                return FDS_ZIP_ERR_CORRUPT;
            FdsZipStatus st = fds_zp_decode_codes(&br, &lh, &dh, out_sb);
            if (st != FDS_ZIP_OK) return st;
        }
        else if (btype == 2)
        {
            /* Dynamic Huffman block */
            u32 hlit_r = 0, hdist_r = 0, hclen_r = 0;
            if (!fds_zp_br_read(&br, 5, &hlit_r) ||
                !fds_zp_br_read(&br, 5, &hdist_r) ||
                !fds_zp_br_read(&br, 4, &hclen_r))
                return FDS_ZIP_ERR_CORRUPT;

            int hlit = (int)hlit_r + 257;
            int hdist = (int)hdist_r + 1;
            int hclen = (int)hclen_r + 4;
            if (hlit > 286 || hdist > 30) return FDS_ZIP_ERR_CORRUPT;

            u8 clen_lens[19];
            memset(clen_lens, 0, sizeof(clen_lens));
            for (int i = 0; i < hclen; i++)
            {
                u32 v = 0;
                if (!fds_zp_br_read(&br, 3, &v)) return FDS_ZIP_ERR_CORRUPT;
                clen_lens[fds_zp_clen_order[i]] = (u8)v;
            }

            FdsZpHuff ch;
            if (!fds_zp_huff_build(&ch, clen_lens, 19)) return FDS_ZIP_ERR_CORRUPT;

            u8 lengths[320];
            memset(lengths, 0, sizeof(lengths));
            int idx = 0;
            int total = hlit + hdist;
            while (idx < total)
            {
                int sym = 0;
                if (!fds_zp_huff_decode(&br, &ch, &sym)) return FDS_ZIP_ERR_CORRUPT;
                if (sym < 16)
                {
                    lengths[idx++] = (u8)sym;
                }
                else
                {
                    u8 val = 0;
                    int rep = 0;
                    u32 ex = 0;
                    if (sym == 16)
                    {
                        if (idx == 0) return FDS_ZIP_ERR_CORRUPT;
                        val = lengths[idx - 1];
                        if (!fds_zp_br_read(&br, 2, &ex)) return FDS_ZIP_ERR_CORRUPT;
                        rep = 3 + (int)ex;
                    }
                    else if (sym == 17)
                    {
                        if (!fds_zp_br_read(&br, 3, &ex)) return FDS_ZIP_ERR_CORRUPT;
                        rep = 3 + (int)ex;
                    }
                    else if (sym == 18)
                    {
                        if (!fds_zp_br_read(&br, 7, &ex)) return FDS_ZIP_ERR_CORRUPT;
                        rep = 11 + (int)ex;
                    }
                    else return FDS_ZIP_ERR_CORRUPT;

                    if (idx + rep > total) return FDS_ZIP_ERR_CORRUPT;
                    while (rep-- > 0) lengths[idx++] = val;
                }
            }

            FdsZpHuff lh, dh;
            if (!fds_zp_huff_build(&lh, lengths, hlit) ||
                !fds_zp_huff_build(&dh, lengths + hlit, hdist))
                return FDS_ZIP_ERR_CORRUPT;
            FdsZipStatus st = fds_zp_decode_codes(&br, &lh, &dh, out_sb);
            if (st != FDS_ZIP_OK) return st;
        }
        else
        {
            return FDS_ZIP_ERR_CORRUPT;
        }

        if (bfinal) return FDS_ZIP_OK;
    }
}

/* ========================================================================= */
/*          RFC 1951 DEFLATE DEFLATE (LZ77 + FIXED HUFFMAN ENCODER)          */
/* ========================================================================= */

typedef struct
{
    SB *out;
    u64 bit_buf;
    int bit_cnt;
} FdsZpBitWriter;

static void fds_zp_bw_put(FdsZpBitWriter *bw, u32 bits, int nbits)
{
    bw->bit_buf |= (u64)bits << bw->bit_cnt;
    bw->bit_cnt += nbits;
    while (bw->bit_cnt >= 8)
    {
        u8 b = (u8)(bw->bit_buf & 0xFF);
        sb_append_n(bw->out, (const char *)&b, 1);
        bw->bit_buf >>= 8;
        bw->bit_cnt -= 8;
    }
}

static void fds_zp_bw_flush(FdsZpBitWriter *bw)
{
    if (bw->bit_cnt > 0)
    {
        u8 b = (u8)(bw->bit_buf & 0xFF);
        sb_append_n(bw->out, (const char *)&b, 1);
        bw->bit_buf = 0;
        bw->bit_cnt = 0;
    }
}

static u32 fds_zp_rev_bits(u32 code, int nbits)
{
    u32 r = 0;
    for (int i = 0; i < nbits; i++)
    {
        r = (r << 1) | (code & 1u);
        code >>= 1;
    }
    return r;
}

static void fds_zp_put_fixed_lit(FdsZpBitWriter *bw, u32 sym)
{
    if (sym <= 143)
        fds_zp_bw_put(bw, fds_zp_rev_bits(0x30u + sym, 8), 8);
    else if (sym <= 255)
        fds_zp_bw_put(bw, fds_zp_rev_bits(0x190u + (sym - 144), 9), 9);
    else if (sym <= 279)
        fds_zp_bw_put(bw, fds_zp_rev_bits(sym - 256, 7), 7);
    else
        fds_zp_bw_put(bw, fds_zp_rev_bits(0xC0u + (sym - 280), 8), 8);
}

static void fds_zp_put_match(FdsZpBitWriter *bw, usize len, usize dist)
{
    int lidx = 0;
    for (int i = 28; i >= 0; i--)
    {
        if (len >= fds_zp_len_base[i]) { lidx = i; break; }
    }
    fds_zp_put_fixed_lit(bw, (u32)(257 + lidx));
    if (fds_zp_len_extra[lidx] > 0)
        fds_zp_bw_put(bw, (u32)(len - fds_zp_len_base[lidx]), fds_zp_len_extra[lidx]);

    int didx = 0;
    for (int i = 29; i >= 0; i--)
    {
        if (dist >= fds_zp_dist_base[i]) { didx = i; break; }
    }
    fds_zp_bw_put(bw, fds_zp_rev_bits((u32)didx, 5), 5);
    if (fds_zp_dist_extra[didx] > 0)
        fds_zp_bw_put(bw, (u32)(dist - fds_zp_dist_base[didx]), fds_zp_dist_extra[didx]);
}

FdsZipStatus fds_deflate_compress(const u8 *src, usize src_len, SB *out_sb)
{
    if (!out_sb || (!src && src_len > 0)) return FDS_ZIP_ERR_INVALID;

    FdsZpBitWriter bw = { out_sb, 0, 0 };
    /* BFINAL=1, BTYPE=01 (fixed Huffman) */
    fds_zp_bw_put(&bw, 1, 1);
    fds_zp_bw_put(&bw, 1, 2);

    enum { HASH_BITS = 14, HASH_SIZE = 1 << HASH_BITS, HASH_MASK = HASH_SIZE - 1 };
    s32 *head = (s32 *)malloc(HASH_SIZE * sizeof(s32));
    if (!head) return FDS_ZIP_ERR_NOMEM;
    for (usize i = 0; i < HASH_SIZE; i++) head[i] = -1;

    usize pos = 0;
    while (pos < src_len)
    {
        usize best_len = 0;
        usize best_dist = 0;

        if (pos + 3 <= src_len)
        {
            u32 h = (((u32)src[pos] << 10) ^ ((u32)src[pos + 1] << 5) ^ (u32)src[pos + 2]) & HASH_MASK;
            s32 cand = head[h];
            head[h] = (s32)pos;

            if (cand >= 0)
            {
                usize dist = pos - (usize)cand;
                if (dist > 0 && dist <= 32768)
                {
                    usize max_l = src_len - pos;
                    if (max_l > 258) max_l = 258;
                    usize l = 0;
                    while (l < max_l && src[(usize)cand + l] == src[pos + l]) l++;
                    if (l >= 3)
                    {
                        best_len = l;
                        best_dist = dist;
                    }
                }
            }
        }

        if (best_len >= 3)
        {
            fds_zp_put_match(&bw, best_len, best_dist);
            usize end = pos + best_len;
            pos++;
            while (pos < end && pos + 3 <= src_len)
            {
                u32 h = (((u32)src[pos] << 10) ^ ((u32)src[pos + 1] << 5) ^ (u32)src[pos + 2]) & HASH_MASK;
                head[h] = (s32)pos;
                pos++;
            }
            pos = end;
        }
        else
        {
            fds_zp_put_fixed_lit(&bw, src[pos++]);
        }
    }

    fds_zp_put_fixed_lit(&bw, 256); /* End of block */
    fds_zp_bw_flush(&bw);
    free(head);
    return FDS_ZIP_OK;
}

/* ========================================================================= */
/*                     RFC 1950 zlib WRAPPER (FDS ADLER-32)                  */
/* ========================================================================= */

FdsZipStatus fds_zlib_decompress(const u8 *src, usize src_len, SB *out_sb)
{
    if (!src || !out_sb || src_len < 6) return FDS_ZIP_ERR_CORRUPT;
    u8 cmf = src[0], flg = src[1];
    if ((cmf & 0x0F) != 8) return FDS_ZIP_ERR_UNSUPPORTED;
    if (((u16)cmf * 256u + (u16)flg) % 31u != 0) return FDS_ZIP_ERR_CORRUPT;
    if (flg & 0x20) return FDS_ZIP_ERR_UNSUPPORTED; /* Preset dict unsupported */

    usize start_cnt = out_sb->count;
    FdsZipStatus st = fds_deflate_decompress(src + 2, src_len - 6, out_sb);
    if (st != FDS_ZIP_OK) return st;

    const u8 *ap = src + src_len - 4;
    u32 stored_adler = ((u32)ap[0] << 24) | ((u32)ap[1] << 16) | ((u32)ap[2] << 8) | (u32)ap[3];
    u32 calc_adler = fds_zp_adler32(out_sb->items + start_cnt, out_sb->count - start_cnt);
    if (calc_adler != stored_adler) return FDS_ZIP_ERR_CORRUPT;
    return FDS_ZIP_OK;
}

FdsZipStatus fds_zlib_compress(const u8 *src, usize src_len, SB *out_sb)
{
    if (!out_sb || (!src && src_len > 0)) return FDS_ZIP_ERR_INVALID;
    u8 hdr[2] = { 0x78, 0x9C };
    sb_append_n(out_sb, (const char *)hdr, 2);
    FdsZipStatus st = fds_deflate_compress(src, src_len, out_sb);
    if (st != FDS_ZIP_OK) return st;
    u32 adler = fds_zp_adler32(src, src_len);
    u8 trl[4] = {
        (u8)((adler >> 24) & 0xFF), (u8)((adler >> 16) & 0xFF),
        (u8)((adler >> 8) & 0xFF),  (u8)(adler & 0xFF)
    };
    sb_append_n(out_sb, (const char *)trl, 4);
    return FDS_ZIP_OK;
}

/* ========================================================================= */
/*                       PKZIP / JAR ARCHIVE READER                          */
/* ========================================================================= */

struct FdsZipReader
{
    const u8 *data;
    usize len;
    char *owned_file_buf;
    FdsZipEntry *entries;
    usize count;
};

static bool fds_zp_is_safe_path(const char *path)
{
    if (!path || !path[0]) return false;
    if (path[0] == '/' || path[0] == '\\') return false;
    if (path[1] == ':') return false; /* Windows drive letter */

    const char *p = path;
    while (*p)
    {
        if (p[0] == '.' && p[1] == '.' &&
            (p[2] == '/' || p[2] == '\\' || p[2] == '\0'))
            return false;
        while (*p && *p != '/' && *p != '\\') p++;
        while (*p == '/' || *p == '\\') p++;
    }
    return true;
}

static void fds_zp_ensure_parent_dirs(const char *full_path)
{
    char tmp[1024];
    usize n = strlen(full_path);
    if (n >= sizeof(tmp)) return;
    memcpy(tmp, full_path, n + 1);
    for (usize i = 1; i < n; i++)
    {
        if (tmp[i] == '/' || tmp[i] == '\\')
        {
            char saved = tmp[i];
            tmp[i] = '\0';
            fds_zp_mkdir(tmp);
            tmp[i] = saved;
        }
    }
}

FdsZipReader *fds_zip_open_mem(const void *data, usize len, FdsZipStatus *out_status)
{
    if (out_status) *out_status = FDS_ZIP_ERR_INVALID;
    if (!data || len < 22) return NULL;

    const u8 *bytes = (const u8 *)data;
    /* Locate End of Central Directory signature 0x06054b50 */
    usize max_scan = len < 65557 ? len : 65557;
    bool found = false;
    usize eocd = 0;
    for (usize i = 22; i <= max_scan; i++)
    {
        usize pos = len - i;
        if (fds_zp_rd32(bytes + pos) == 0x06054b50u)
        {
            eocd = pos;
            found = true;
            break;
        }
    }
    if (!found)
    {
        if (out_status) *out_status = FDS_ZIP_ERR_FORMAT;
        return NULL;
    }

    u16 total_entries = fds_zp_rd16(bytes + eocd + 10);
    u32 cd_size = fds_zp_rd32(bytes + eocd + 12);
    u32 cd_off = fds_zp_rd32(bytes + eocd + 16);
    if ((usize)cd_off + (usize)cd_size > len)
    {
        if (out_status) *out_status = FDS_ZIP_ERR_CORRUPT;
        return NULL;
    }

    FdsZipReader *zr = (FdsZipReader *)calloc(1, sizeof(FdsZipReader));
    if (!zr) { if (out_status) *out_status = FDS_ZIP_ERR_NOMEM; return NULL; }
    zr->data = bytes;
    zr->len = len;
    if (total_entries > 0)
    {
        zr->entries = (FdsZipEntry *)calloc(total_entries, sizeof(FdsZipEntry));
        if (!zr->entries)
        {
            free(zr);
            if (out_status) *out_status = FDS_ZIP_ERR_NOMEM;
            return NULL;
        }
    }

    usize pos = cd_off;
    for (u16 i = 0; i < total_entries; i++)
    {
        if (pos + 46 > len || fds_zp_rd32(bytes + pos) != 0x02014b50u)
        {
            fds_zip_close(zr);
            if (out_status) *out_status = FDS_ZIP_ERR_CORRUPT;
            return NULL;
        }
        FdsZipEntry *e = &zr->entries[zr->count++];
        e->method = fds_zp_rd16(bytes + pos + 10);
        e->crc32 = fds_zp_rd32(bytes + pos + 16);
        e->comp_size = fds_zp_rd32(bytes + pos + 20);
        e->uncomp_size = fds_zp_rd32(bytes + pos + 24);
        u16 name_len = fds_zp_rd16(bytes + pos + 28);
        u16 extra_len = fds_zp_rd16(bytes + pos + 30);
        u16 cmt_len = fds_zp_rd16(bytes + pos + 32);
        e->local_header_off = fds_zp_rd32(bytes + pos + 42);

        if (pos + 46 + name_len > len)
        {
            fds_zip_close(zr);
            if (out_status) *out_status = FDS_ZIP_ERR_CORRUPT;
            return NULL;
        }
        e->name = fds_zp_strndup((const char *)(bytes + pos + 46), name_len);
        if (!e->name)
        {
            fds_zip_close(zr);
            if (out_status) *out_status = FDS_ZIP_ERR_NOMEM;
            return NULL;
        }
        e->is_dir = (name_len > 0 && e->name[name_len - 1] == '/');
        pos += 46 + name_len + extra_len + cmt_len;
    }

    if (out_status) *out_status = FDS_ZIP_OK;
    return zr;
}

FdsZipReader *fds_zip_open_file(const char *filepath, FdsZipStatus *out_status)
{
    if (!filepath) { if (out_status) *out_status = FDS_ZIP_ERR_INVALID; return NULL; }
    char *data = NULL;
    usize len = 0;
    if (!fds_read_entire_file(filepath, &data, &len))
    {
        if (out_status) *out_status = FDS_ZIP_ERR_IO;
        return NULL;
    }
    FdsZipReader *zr = fds_zip_open_mem(data, len, out_status);
    if (!zr)
    {
        fds_free(data);
        return NULL;
    }
    zr->owned_file_buf = data;
    return zr;
}

void fds_zip_close(FdsZipReader *zr)
{
    if (!zr) return;
    for (usize i = 0; i < zr->count; i++)
        free(zr->entries[i].name);
    free(zr->entries);
    if (zr->owned_file_buf) fds_free(zr->owned_file_buf);
    free(zr);
}

usize fds_zip_count(const FdsZipReader *zr)
{
    return zr ? zr->count : 0;
}

const FdsZipEntry *fds_zip_get_entry(const FdsZipReader *zr, usize index)
{
    if (!zr || index >= zr->count) return NULL;
    return &zr->entries[index];
}

s64 fds_zip_find(const FdsZipReader *zr, const char *name)
{
    if (!zr || !name) return -1;
    for (usize i = 0; i < zr->count; i++)
        if (strcmp(zr->entries[i].name, name) == 0)
            return (s64)i;
    return -1;
}

FdsZipStatus fds_zip_extract_mem(const FdsZipReader *zr, usize index, SB *out_sb)
{
    if (!zr || !out_sb || index >= zr->count) return FDS_ZIP_ERR_INVALID;
    const FdsZipEntry *e = &zr->entries[index];
    if (e->is_dir) return FDS_ZIP_OK;

    usize lh = e->local_header_off;
    if (lh + 30 > zr->len || fds_zp_rd32(zr->data + lh) != 0x04034b50u)
        return FDS_ZIP_ERR_CORRUPT;

    u16 lname_len = fds_zp_rd16(zr->data + lh + 26);
    u16 lextra_len = fds_zp_rd16(zr->data + lh + 28);
    usize data_off = lh + 30 + lname_len + lextra_len;
    if (data_off + e->comp_size > zr->len)
        return FDS_ZIP_ERR_CORRUPT;

    usize start_cnt = out_sb->count;
    if (e->method == 0)
    {
        sb_append_n(out_sb, (const char *)(zr->data + data_off), e->comp_size);
    }
    else if (e->method == 8)
    {
        FdsZipStatus st = fds_deflate_decompress(zr->data + data_off, e->comp_size, out_sb);
        if (st != FDS_ZIP_OK) return st;
    }
    else
    {
        return FDS_ZIP_ERR_UNSUPPORTED;
    }

    usize got_len = out_sb->count - start_cnt;
    if (got_len != e->uncomp_size) return FDS_ZIP_ERR_CORRUPT;
    u32 crc = fds_zp_crc32(out_sb->items + start_cnt, got_len);
    if (crc != e->crc32) return FDS_ZIP_ERR_CORRUPT;
    return FDS_ZIP_OK;
}

FdsZipStatus fds_zip_extract_to_file(const FdsZipReader *zr, usize index, const char *out_path)
{
    if (!zr || !out_path || index >= zr->count) return FDS_ZIP_ERR_INVALID;
    fds_zp_ensure_parent_dirs(out_path);
    SB buf = sb_new();
    FdsZipStatus st = fds_zip_extract_mem(zr, index, &buf);
    if (st == FDS_ZIP_OK)
    {
        FILE *f = fopen(out_path, "wb");
        if (!f) st = FDS_ZIP_ERR_IO;
        else
        {
            bool ok = (buf.count == 0 || fwrite(buf.items, 1, buf.count, f) == buf.count);
            if (fclose(f) != 0 || !ok) st = FDS_ZIP_ERR_IO;
        }
    }
    sb_free(&buf);
    return st;
}

FdsZipStatus fds_zip_extract_all(const FdsZipReader *zr, const char *dest_dir)
{
    if (!zr || !dest_dir || !dest_dir[0]) return FDS_ZIP_ERR_INVALID;
    fds_zp_mkdir(dest_dir);

    for (usize i = 0; i < zr->count; i++)
    {
        const FdsZipEntry *e = &zr->entries[i];
        if (!fds_zp_is_safe_path(e->name)) return FDS_ZIP_ERR_PATH_UNSAFE;

        char full[1024];
        snprintf(full, sizeof(full), "%s/%s", dest_dir, e->name);
        if (e->is_dir)
        {
            fds_zp_ensure_parent_dirs(full);
            fds_zp_mkdir(full);
        }
        else
        {
            FdsZipStatus st = fds_zip_extract_to_file(zr, i, full);
            if (st != FDS_ZIP_OK) return st;
        }
    }
    return FDS_ZIP_OK;
}

/* ========================================================================= */
/*                       PKZIP / JAR ARCHIVE WRITER                          */
/* ========================================================================= */

typedef struct
{
    char *name;
    u16 method;
    u32 crc32;
    u32 comp_size;
    u32 uncomp_size;
    u32 local_off;
} FdsZwMeta;

struct FdsZipWriter
{
    SB body;
    FdsZwMeta *metas;
    usize count;
    usize cap;
};

FdsZipWriter *fds_zip_writer_create(void)
{
    FdsZipWriter *zw = (FdsZipWriter *)calloc(1, sizeof(FdsZipWriter));
    if (!zw) return NULL;
    zw->body = sb_new();
    return zw;
}

void fds_zip_writer_free(FdsZipWriter *zw)
{
    if (!zw) return;
    sb_free(&zw->body);
    for (usize i = 0; i < zw->count; i++)
        free(zw->metas[i].name);
    free(zw->metas);
    free(zw);
}

FdsZipStatus fds_zip_writer_add_mem(FdsZipWriter *zw,
                                    const char *entry_name,
                                    const void *data,
                                    usize len,
                                    bool compress)
{
    if (!zw || !entry_name || !entry_name[0] || (!data && len > 0))
        return FDS_ZIP_ERR_INVALID;

    u32 crc = fds_zp_crc32(data, len);
    u16 method = 0;
    SB comp = sb_new();
    const u8 *payload = (const u8 *)data;
    usize payload_len = len;

    if (compress && len > 0)
    {
        if (fds_deflate_compress((const u8 *)data, len, &comp) == FDS_ZIP_OK && comp.count < len)
        {
            method = 8;
            payload = (const u8 *)comp.items;
            payload_len = comp.count;
        }
    }

    if (zw->count == zw->cap)
    {
        usize nc = zw->cap ? zw->cap * 2 : 16;
        FdsZwMeta *nm = (FdsZwMeta *)realloc(zw->metas, nc * sizeof(FdsZwMeta));
        if (!nm) { sb_free(&comp); return FDS_ZIP_ERR_NOMEM; }
        zw->metas = nm;
        zw->cap = nc;
    }

    u32 local_off = (u32)zw->body.count;
    u16 nlen = (u16)strlen(entry_name);

    /* Local File Header (0x04034b50) */
    fds_zp_wr32(&zw->body, 0x04034b50u);
    fds_zp_wr16(&zw->body, 20);               /* version needed */
    fds_zp_wr16(&zw->body, 0);                /* flags */
    fds_zp_wr16(&zw->body, method);
    fds_zp_wr16(&zw->body, 0);                /* mod time */
    fds_zp_wr16(&zw->body, 0);                /* mod date */
    fds_zp_wr32(&zw->body, crc);
    fds_zp_wr32(&zw->body, (u32)payload_len);
    fds_zp_wr32(&zw->body, (u32)len);
    fds_zp_wr16(&zw->body, nlen);
    fds_zp_wr16(&zw->body, 0);                /* extra len */
    sb_append_n(&zw->body, entry_name, nlen);
    if (payload_len > 0)
        sb_append_n(&zw->body, (const char *)payload, payload_len);

    FdsZwMeta *m = &zw->metas[zw->count++];
    m->name = fds_zp_strndup(entry_name, nlen);
    m->method = method;
    m->crc32 = crc;
    m->comp_size = (u32)payload_len;
    m->uncomp_size = (u32)len;
    m->local_off = local_off;

    sb_free(&comp);
    return FDS_ZIP_OK;
}

FdsZipStatus fds_zip_writer_add_file(FdsZipWriter *zw,
                                     const char *entry_name,
                                     const char *filepath,
                                     bool compress)
{
    if (!zw || !entry_name || !filepath) return FDS_ZIP_ERR_INVALID;
    char *data = NULL;
    usize len = 0;
    if (!fds_read_entire_file(filepath, &data, &len)) return FDS_ZIP_ERR_IO;
    FdsZipStatus st = fds_zip_writer_add_mem(zw, entry_name, data, len, compress);
    fds_free(data);
    return st;
}

FdsZipStatus fds_zip_writer_finish_mem(FdsZipWriter *zw, SB *out_sb)
{
    if (!zw || !out_sb) return FDS_ZIP_ERR_INVALID;
    sb_append_n(out_sb, zw->body.items, zw->body.count);

    u32 cd_off = (u32)out_sb->count;
    for (usize i = 0; i < zw->count; i++)
    {
        const FdsZwMeta *m = &zw->metas[i];
        u16 nlen = (u16)strlen(m->name);
        /* Central Directory File Header (0x02014b50) */
        fds_zp_wr32(out_sb, 0x02014b50u);
        fds_zp_wr16(out_sb, 20);              /* version made by */
        fds_zp_wr16(out_sb, 20);              /* version needed */
        fds_zp_wr16(out_sb, 0);               /* flags */
        fds_zp_wr16(out_sb, m->method);
        fds_zp_wr16(out_sb, 0);               /* mod time */
        fds_zp_wr16(out_sb, 0);               /* mod date */
        fds_zp_wr32(out_sb, m->crc32);
        fds_zp_wr32(out_sb, m->comp_size);
        fds_zp_wr32(out_sb, m->uncomp_size);
        fds_zp_wr16(out_sb, nlen);
        fds_zp_wr16(out_sb, 0);               /* extra len */
        fds_zp_wr16(out_sb, 0);               /* comment len */
        fds_zp_wr16(out_sb, 0);               /* disk start */
        fds_zp_wr16(out_sb, 0);               /* internal attr */
        fds_zp_wr32(out_sb, 0);               /* external attr */
        fds_zp_wr32(out_sb, m->local_off);
        sb_append_n(out_sb, m->name, nlen);
    }

    u32 cd_size = (u32)out_sb->count - cd_off;
    /* End of Central Directory (0x06054b50) */
    fds_zp_wr32(out_sb, 0x06054b50u);
    fds_zp_wr16(out_sb, 0);
    fds_zp_wr16(out_sb, 0);
    fds_zp_wr16(out_sb, (u16)zw->count);
    fds_zp_wr16(out_sb, (u16)zw->count);
    fds_zp_wr32(out_sb, cd_size);
    fds_zp_wr32(out_sb, cd_off);
    fds_zp_wr16(out_sb, 0);
    return FDS_ZIP_OK;
}

FdsZipStatus fds_zip_writer_save(FdsZipWriter *zw, const char *filepath)
{
    if (!zw || !filepath) return FDS_ZIP_ERR_INVALID;
    SB full = sb_new();
    FdsZipStatus st = fds_zip_writer_finish_mem(zw, &full);
    if (st == FDS_ZIP_OK)
    {
        FILE *f = fopen(filepath, "wb");
        if (!f) st = FDS_ZIP_ERR_IO;
        else
        {
            bool ok = (full.count == 0 || fwrite(full.items, 1, full.count, f) == full.count);
            if (fclose(f) != 0 || !ok) st = FDS_ZIP_ERR_IO;
        }
    }
    sb_free(&full);
    return st;
}

#endif /* FDS_ZIP_IMPL_GUARD */
#endif /* FDS_ZIP_IMPLEMENTATION */

#endif /* FDS_ZIP_H */