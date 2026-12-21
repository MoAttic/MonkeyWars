/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Zip reading for a zipped ROM: the central directory, stored and deflate entries, CRC-32.
 * Written from RFC 1951 (canonical Huffman decoding by code counts) and the zip APPNOTE; no third-party code.
 */
#include "packaging/native/inst_zip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- inflate ---- */

typedef struct {
    const uint8_t *in;
    size_t in_size, in_at;
    uint32_t bits;
    int bit_count;
    uint8_t *out;
    size_t out_size, out_at;
} Inflate;

typedef struct {
    uint16_t count[16];
    uint16_t symbol[288];
} Huffman;

/**
 * Takes n bits from the deflate stream.
 * @param s The inflate state.
 * @param n Bit count, at most 16.
 * @return The bits, -1 when the input ends.
 */
static int need(Inflate *s, int n)
{
    while (s->bit_count < n) {
        if (s->in_at >= s->in_size) return -1;
        s->bits |= (uint32_t)s->in[s->in_at++] << s->bit_count;
        s->bit_count += 8;
    }
    const int value = (int)(s->bits & ((1u << n) - 1u));
    s->bits >>= n;
    s->bit_count -= n;
    return value;
}

/**
 * Builds the decoder for code lengths[0..n).
 * @param h Receives the decoder.
 * @param lengths The code lengths.
 * @param n Their count.
 * @return 0, or -1 when the lengths over-subscribe the code space.
 */
static int build(Huffman *h, const uint8_t *lengths, int n)
{
    memset(h->count, 0, sizeof h->count);
    for (int i = 0; i < n; i++) h->count[lengths[i]]++;
    int left = 1;
    for (int len = 1; len < 16; len++) {
        left = (left << 1) - h->count[len];
        if (left < 0) return -1;
    }
    uint16_t offset[16] = {0};
    for (int len = 1; len < 15; len++) offset[len + 1] = (uint16_t)(offset[len] + h->count[len]);
    for (int i = 0; i < n; i++)
        if (lengths[i]) h->symbol[offset[lengths[i]]++] = (uint16_t)i;
    return 0;
}

/**
 * Decodes one symbol.
 * @param s The inflate state.
 * @param h The decoder.
 * @return The symbol, -1 for bad input.
 */
static int decode(Inflate *s, const Huffman *h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        const int bit = need(s, 1);
        if (bit < 0) return -1;
        code |= bit;
        const int count = h->count[len];
        if (code - count < first) return h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static const uint16_t length_base[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                         31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t length_extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                         2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t dist_base[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,
                                       33,  49,  65,  97,  129, 193,  257,  385,  513,  769,
                                       1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t dist_extra[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                       6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

/**
 * Decodes the literal and match codes of one block.
 * @param s The inflate state.
 * @param lit The literal and length decoder.
 * @param dist The distance decoder.
 * @return 0 at the end of the block, -1 for bad input.
 */
static int codes(Inflate *s, const Huffman *lit, const Huffman *dist)
{
    for (;;) {
        int sym = decode(s, lit);
        if (sym < 0) return -1;
        if (sym < 256) {
            if (s->out_at >= s->out_size) return -1;
            s->out[s->out_at++] = (uint8_t)sym;
        } else if (sym == 256) {
            return 0;
        } else {
            sym -= 257;
            if (sym >= 29) return -1;
            int extra = need(s, length_extra[sym]);
            if (extra < 0) return -1;
            const size_t length = (size_t)length_base[sym] + (size_t)extra;
            const int ds = decode(s, dist);
            if (ds < 0 || ds >= 30) return -1;
            extra = need(s, dist_extra[ds]);
            if (extra < 0) return -1;
            const size_t back = (size_t)dist_base[ds] + (size_t)extra;
            if (back > s->out_at || length > s->out_size - s->out_at) return -1;
            for (size_t i = 0; i < length; i++, s->out_at++) s->out[s->out_at] = s->out[s->out_at - back];
        }
    }
}

/**
 * Inflates one block that uses the fixed codes.
 * @param s The inflate state.
 * @return 0 or -1.
 */
static int fixed_block(Inflate *s)
{
    uint8_t lengths[288];
    int i = 0;
    for (; i < 144; i++) lengths[i] = 8;
    for (; i < 256; i++) lengths[i] = 9;
    for (; i < 280; i++) lengths[i] = 7;
    for (; i < 288; i++) lengths[i] = 8;
    Huffman lit, dist;
    uint8_t d[30];
    memset(d, 5, sizeof d);
    if (build(&lit, lengths, 288) || build(&dist, d, 30)) return -1;
    return codes(s, &lit, &dist);
}

/**
 * Inflates one block that carries its own codes.
 * @param s The inflate state.
 * @return 0 or -1.
 */
static int dynamic_block(Inflate *s)
{
    static const uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    int nlen = need(s, 5), ndist = need(s, 5), ncode = need(s, 4);
    if (nlen < 0 || ndist < 0 || ncode < 0) return -1;
    nlen += 257;
    ndist += 1;
    ncode += 4;
    if (nlen > 286 || ndist > 30) return -1;
    uint8_t lengths[320] = {0};
    for (int i = 0; i < ncode; i++) {
        const int v = need(s, 3);
        if (v < 0) return -1;
        lengths[order[i]] = (uint8_t)v;
    }
    Huffman lencode, lit, dist;
    if (build(&lencode, lengths, 19)) return -1;
    memset(lengths, 0, sizeof lengths);
    for (int i = 0; i < nlen + ndist;) {
        const int sym = decode(s, &lencode);
        if (sym < 0) return -1;
        if (sym < 16) {
            lengths[i++] = (uint8_t)sym;
            continue;
        }
        int repeat, value = 0;
        if (sym == 16) {
            if (!i) return -1;
            value = lengths[i - 1];
            repeat = need(s, 2);
            repeat += 3;
        } else if (sym == 17) {
            repeat = need(s, 3);
            repeat += 3;
        } else {
            repeat = need(s, 7);
            repeat += 11;
        }
        if (repeat < 3 || i + repeat > nlen + ndist) return -1;
        while (repeat--) lengths[i++] = (uint8_t)value;
    }
    if (!lengths[256] || build(&lit, lengths, nlen) || build(&dist, lengths + nlen, ndist)) return -1;
    return codes(s, &lit, &dist);
}

/**
 * Inflates a raw deflate stream into exactly size bytes.
 * @param in The stream.
 * @param in_size Its length.
 * @param out Receives the bytes.
 * @param size The exact unpacked size.
 * @return true when the stream is valid and ends there.
 */
static bool inflate_exact(const uint8_t *in, size_t in_size, uint8_t *out, size_t size)
{
    Inflate s = {.in = in, .in_size = in_size, .out = out, .out_size = size};
    int last;
    do {
        last = need(&s, 1);
        const int type = need(&s, 2);
        if (last < 0 || type < 0) return false;
        int status;
        if (type == 0) {
            s.bits = 0;
            s.bit_count = 0;
            if (s.in_size - s.in_at < 4) return false;
            const unsigned len = s.in[s.in_at] | (unsigned)s.in[s.in_at + 1] << 8;
            const unsigned inv = s.in[s.in_at + 2] | (unsigned)s.in[s.in_at + 3] << 8;
            s.in_at += 4;
            if (len != (~inv & 0xffffu) || len > s.in_size - s.in_at || len > s.out_size - s.out_at) return false;
            memcpy(s.out + s.out_at, s.in + s.in_at, len);
            s.in_at += len;
            s.out_at += len;
            status = 0;
        } else if (type == 1) {
            status = fixed_block(&s);
        } else if (type == 2) {
            status = dynamic_block(&s);
        } else {
            return false;
        }
        if (status) return false;
    } while (!last);
    return s.out_at == size;
}

/* ---- CRC-32 (IEEE) ---- */

/**
 * Computes the CRC-32 of a buffer.
 * @param bytes The bytes.
 * @param size Their count.
 * @return The checksum.
 */
static uint32_t crc32_of(const uint8_t *bytes, size_t size)
{
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t n = 0; n < 256; n++) {
            uint32_t c = n;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[n] = c;
        }
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; i++) crc = table[(crc ^ bytes[i]) & 0xff] ^ (crc >> 8);
    return ~crc;
}

/* ---- zip ---- */

typedef struct {
    char *name;
    uint32_t crc, compressed, size, offset;
    uint16_t method, flags;
} ZipEntry;

struct InstZip {
    FILE *file;
    uint64_t file_size;
    ZipEntry *entries;
    size_t count;
};

/**
 * Reads a little-endian 16-bit field.
 * @param p Two readable bytes.
 * @return The value.
 */
static uint16_t read_le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (unsigned)p[1] << 8);
}

/**
 * Reads a little-endian 32-bit field.
 * @param p Four readable bytes.
 * @return The value.
 */
static uint32_t read_le32(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/**
 * Stores a failure reason.
 * @param error The buffer, may be nullptr.
 * @param capacity Its size.
 * @param text The reason.
 */
static void fail(char *error, size_t capacity, const char *text)
{
    if (error && capacity) snprintf(error, capacity, "%s", text);
}

void inst_zip_close(InstZip *zip)
{
    if (!zip) return;
    for (size_t i = 0; i < zip->count; i++) free(zip->entries[i].name);
    free(zip->entries);
    if (zip->file) fclose(zip->file);
    free(zip);
}

InstZip *inst_zip_open(const char *path, char *error, size_t capacity)
{
    InstZip *zip = calloc(1, sizeof *zip);
    uint8_t *directory = nullptr;
    if (!zip) {
        fail(error, capacity, "out of memory");
        return nullptr;
    }
    zip->file = fopen(path, "rb");
    if (!zip->file || fseek(zip->file, 0, SEEK_END)) {
        fail(error, capacity, "cannot read the file");
        goto bad;
    }
    const long end = ftell(zip->file);
    if (end < 22) {
        fail(error, capacity, "not a zip file");
        goto bad;
    }
    zip->file_size = (uint64_t)end;
    const size_t tail = zip->file_size < 65557 ? (size_t)zip->file_size : 65557;
    uint8_t *buffer = malloc(tail);
    if (!buffer || fseek(zip->file, end - (long)tail, SEEK_SET) || fread(buffer, 1, tail, zip->file) != tail) {
        free(buffer);
        fail(error, capacity, "cannot read the file");
        goto bad;
    }
    long eocd = -1;
    for (long i = (long)tail - 22; i >= 0; i--)
        if (read_le32(buffer + i) == 0x06054b50u && (size_t)i + 22 + read_le16(buffer + i + 20) <= tail) {
            eocd = i;
            break;
        }
    if (eocd < 0) {
        free(buffer);
        fail(error, capacity, "not a zip file (no end of central directory)");
        goto bad;
    }
    const size_t entries = read_le16(buffer + eocd + 10);
    const uint32_t dir_size = read_le32(buffer + eocd + 12), dir_offset = read_le32(buffer + eocd + 16);
    free(buffer);
    if (entries == 0xffff || dir_size == 0xffffffffu || dir_offset == 0xffffffffu) {
        fail(error, capacity, "zip64 archives are not supported");
        goto bad;
    }
    if ((uint64_t)dir_offset + dir_size > zip->file_size || dir_size > (64u << 20)) {
        fail(error, capacity, "damaged zip directory");
        goto bad;
    }
    directory = malloc(dir_size ? dir_size : 1);
    if (!directory || fseek(zip->file, (long)dir_offset, SEEK_SET) ||
        fread(directory, 1, dir_size, zip->file) != dir_size) {
        fail(error, capacity, "cannot read the zip directory");
        goto bad;
    }
    zip->entries = calloc(entries ? entries : 1, sizeof *zip->entries);
    if (!zip->entries) {
        fail(error, capacity, "out of memory");
        goto bad;
    }
    size_t at = 0;
    for (size_t i = 0; i < entries; i++) {
        if (dir_size - at < 46 || read_le32(directory + at) != 0x02014b50u) {
            fail(error, capacity, "damaged zip directory");
            goto bad;
        }
        const uint8_t *p = directory + at;
        const size_t name_len = read_le16(p + 28), extra = read_le16(p + 30), comment = read_le16(p + 32);
        if (dir_size - at - 46 < name_len + extra + comment) {
            fail(error, capacity, "damaged zip directory");
            goto bad;
        }
        ZipEntry *e = &zip->entries[i];
        e->flags = read_le16(p + 8);
        e->method = read_le16(p + 10);
        e->crc = read_le32(p + 16);
        e->compressed = read_le32(p + 20);
        e->size = read_le32(p + 24);
        e->offset = read_le32(p + 42);
        e->name = malloc(name_len + 1);
        if (!e->name) {
            fail(error, capacity, "out of memory");
            goto bad;
        }
        memcpy(e->name, p + 46, name_len);
        e->name[name_len] = 0;
        zip->count = i + 1;
        at += 46 + name_len + extra + comment;
    }
    free(directory);
    return zip;
bad:
    free(directory);
    inst_zip_close(zip);
    return nullptr;
}

size_t inst_zip_count(const InstZip *zip)
{
    return zip->count;
}

const char *inst_zip_name(const InstZip *zip, size_t index)
{
    return zip->entries[index].name;
}

bool inst_zip_is_directory(const InstZip *zip, size_t index)
{
    const size_t n = strlen(zip->entries[index].name);
    return n && zip->entries[index].name[n - 1] == '/';
}

void *inst_zip_extract(InstZip *zip, size_t index, size_t maximum, size_t *size, char *error, size_t capacity)
{
    const ZipEntry *e = &zip->entries[index];
    *size = 0;
    if (e->flags & 1u) {
        fail(error, capacity, "encrypted entries are not supported");
        return nullptr;
    }
    if (e->method != 0 && e->method != 8) {
        fail(error, capacity, "unsupported compression method");
        return nullptr;
    }
    if (e->size > maximum) {
        fail(error, capacity, "entry is larger than allowed");
        return nullptr;
    }
    if (e->method == 0 && e->compressed != e->size) {
        fail(error, capacity, "damaged entry");
        return nullptr;
    }
    uint8_t header[30];
    if ((uint64_t)e->offset + 30 > zip->file_size || fseek(zip->file, (long)e->offset, SEEK_SET) ||
        fread(header, 1, sizeof header, zip->file) != sizeof header || read_le32(header) != 0x04034b50u) {
        fail(error, capacity, "damaged entry header");
        return nullptr;
    }
    const uint64_t data = (uint64_t)e->offset + 30 + read_le16(header + 26) + read_le16(header + 28);
    if (data + e->compressed > zip->file_size) {
        fail(error, capacity, "damaged entry extent");
        return nullptr;
    }
    uint8_t *packed = malloc(e->compressed ? e->compressed : 1);
    uint8_t *out = malloc((size_t)e->size + 1);
    if (!packed || !out || fseek(zip->file, (long)data, SEEK_SET) ||
        fread(packed, 1, e->compressed, zip->file) != e->compressed) {
        free(packed);
        free(out);
        fail(error, capacity, "cannot read the entry");
        return nullptr;
    }
    bool ok;
    if (e->method == 0) {
        memcpy(out, packed, e->size);
        ok = true;
    } else {
        ok = inflate_exact(packed, e->compressed, out, e->size);
    }
    free(packed);
    if (!ok || crc32_of(out, e->size) != e->crc) {
        free(out);
        fail(error, capacity, "damaged entry (data does not match its checksum)");
        return nullptr;
    }
    out[e->size] = 0;
    *size = e->size;
    return out;
}
