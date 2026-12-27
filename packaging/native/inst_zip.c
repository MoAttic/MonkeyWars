/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * Zip reading for a zipped ROM: the central directory, stored and deflate entries, CRC-32.
 * Written from RFC 1951 (canonical Huffman decoding by code counts) and the zip APPNOTE; no third-party code.
 */
#ifndef _WIN32
/* The feature test macro POSIX names, reserved on purpose. */
#define _POSIX_C_SOURCE 200809L /* NOLINT(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp) */
#endif
#include "packaging/native/inst_zip.h"
#include "code/qcommon/com_hash.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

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
        s->bits |= (uint32_t)s->in[s->in_at++] << (unsigned)s->bit_count;
        s->bit_count += 8;
    }
    const int value = (int)(s->bits & ((1u << (unsigned)n) - 1u));
    s->bits >>= (unsigned)n;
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
        left = left * 2 - h->count[len];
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
        code += bit; /* the low bit of code is clear here */
        const int count = h->count[len];
        if (code - count < first) return h->symbol[index + (code - first)];
        index += count;
        first += count;
        first *= 2;
        code *= 2;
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
        int value = 0;
        if (sym == 16) {
            if (!i) return -1;
            value = lengths[i - 1];
        }
        int bits = 2;
        if (sym != 16)
            bits = sym == 17 ? 3 : 7;
        const int extra = need(s, bits);
        if (extra < 0) return -1;
        int repeat = extra + (sym == 18 ? 11 : 3);
        if (i + repeat > nlen + ndist) return -1;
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
            const unsigned len = (unsigned)s.in[s.in_at] | (unsigned)s.in[s.in_at + 1] << 8u;
            const unsigned inv = (unsigned)s.in[s.in_at + 2] | (unsigned)s.in[s.in_at + 3] << 8u;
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
            for (int k = 0; k < 8; k++) c = c & 1u ? 0xedb88320u ^ (c >> 1u) : c >> 1u;
            table[n] = c;
        }
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < size; i++) crc = table[(crc ^ bytes[i]) & 0xffu] ^ (crc >> 8u);
    return ~crc;
}

uint32_t inst_zip_crc32(const void *data, size_t size)
{
    return crc32_of(data ? (const uint8_t *)data : (const uint8_t *)"", size);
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
    return (uint16_t)((unsigned)p[0] | (unsigned)p[1] << 8u);
}

/**
 * Reads a little-endian 32-bit field.
 * @param p Four readable bytes.
 * @return The value.
 */
static uint32_t read_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8u | (uint32_t)p[2] << 16u | (uint32_t)p[3] << 24u;
}

/**
 * Stores a failure reason.
 * @param error The buffer, may be nullptr.
 * @param capacity Its size.
 * @param text The reason.
 */
static void fail(char *error, size_t capacity, const char *text)
{
    if (error && capacity && snprintf(error, capacity, "%s", text) < 0) error[0] = '\0';
}

void inst_zip_close(InstZip *zip)
{
    if (!zip) return;
    for (size_t i = 0; i < zip->count; i++) free(zip->entries[i].name);
    free(zip->entries);
    if (zip->file && fclose(zip->file) != 0) perror("zip: close");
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
    if ((uint64_t)dir_offset + dir_size > zip->file_size || dir_size > (64u << 20u)) {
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

/* ---- Uncompressed STORE-mode .pk3 (ZIP) writer ---- */

enum {
    ZIP_WRITER_IOBUF = 256u * 1024u,
    ZIP_ALIGN_BYTES = 8u,
    ZIP_ALIGN_EXTRA_TAG = 0x4D54u /* "MT" MoTech alignment extra field */
};

typedef struct {
    char *name;
    uint16_t name_len;
    uint32_t name_hash;
    uint32_t crc;
    uint32_t size;
    uint32_t local_offset;
} ZipWriteEntry;

struct InstZipWriter {
    FILE *file;
    char *io_buf;
    char *path;
    uint64_t offset;
    ZipWriteEntry *entries;
    size_t count;
    size_t cap;
    uint32_t *hash_slots; /* 1-based entry index, 0 = empty */
    size_t hash_cap;
    bool failed;
};

static void write_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)(((uint32_t)v >> 8u) & 0xffu);
}

static void write_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xffu);
    p[1] = (uint8_t)((v >> 8u) & 0xffu);
    p[2] = (uint8_t)((v >> 16u) & 0xffu);
    p[3] = (uint8_t)((v >> 24u) & 0xffu);
}

static bool valid_entry_name(const char *name)
{
    if (!name || !*name || *name == '/' || strchr(name, '\\')) return false;
    const size_t len = strlen(name);
    if (len > 4096u || name[len - 1] == '/') return false;
    const char *p = name;
    while (*p) {
        const char *slash = strchr(p, '/');
        const size_t seg = slash ? (size_t)(slash - p) : strlen(p);
        if (seg == 0 || (seg == 1 && p[0] == '.') || (seg == 2 && p[0] == '.' && p[1] == '.')) return false;
        if (!slash) break;
        p = slash + 1;
    }
    return true;
}

static bool writer_rehash(InstZipWriter *w, size_t new_cap)
{
    uint32_t *slots = calloc(new_cap, sizeof *slots);
    if (!slots) return false;
    const size_t mask = new_cap - 1u;
    for (size_t i = 0; i < w->count; ++i) {
        size_t pos = w->entries[i].name_hash & mask;
        while (slots[pos]) pos = (pos + 1u) & mask;
        slots[pos] = (uint32_t)(i + 1u);
    }
    free(w->hash_slots);
    w->hash_slots = slots;
    w->hash_cap = new_cap;
    return true;
}

static bool writer_has_name(const InstZipWriter *w, const char *name, uint32_t hash)
{
    if (!w->hash_cap) return false;
    const size_t mask = w->hash_cap - 1u;
    size_t pos = hash & mask;
    while (w->hash_slots[pos]) {
        const ZipWriteEntry *e = &w->entries[w->hash_slots[pos] - 1u];
        if (e->name_hash == hash && strcmp(e->name, name) == 0) return true;
        pos = (pos + 1u) & mask;
    }
    return false;
}

static void writer_free_inner(InstZipWriter *w)
{
    if (!w) return;
    for (size_t i = 0; i < w->count; ++i) free(w->entries[i].name);
    free(w->entries);
    free(w->hash_slots);
    free(w->io_buf);
    free(w->path);
    free(w);
}

InstZipWriter *inst_zip_writer_create(const char *path, char *error, size_t capacity)
{
    if (!path || !*path) {
        fail(error, capacity, "invalid archive path");
        errno = EINVAL;
        return nullptr;
    }
    InstZipWriter *w = calloc(1, sizeof *w);
    if (!w) {
        fail(error, capacity, "out of memory");
        errno = ENOMEM;
        return nullptr;
    }
    const size_t path_size = strlen(path) + 1u;
    w->path = malloc(path_size);
    w->io_buf = malloc(ZIP_WRITER_IOBUF);
    if (!w->path || !w->io_buf || !writer_rehash(w, 1024u)) {
        writer_free_inner(w);
        fail(error, capacity, "out of memory");
        errno = ENOMEM;
        return nullptr;
    }
    memcpy(w->path, path, path_size);
    w->file = fopen(path, "wb");
    if (!w->file || setvbuf(w->file, w->io_buf, _IOFBF, ZIP_WRITER_IOBUF) != 0) {
        const int saved = errno;
        if (w->file && fclose(w->file) != 0) perror("zip: close");
        writer_free_inner(w);
        fail(error, capacity, "cannot create archive file");
        errno = saved;
        return nullptr;
    }
    return w;
}

int inst_zip_writer_add(InstZipWriter *w, const char *name, const void *data, size_t size)
{
    const bool usable = w && !w->failed;
    const bool unbacked = size && !data;
    if (!usable || !valid_entry_name(name) || unbacked) {
        errno = EINVAL;
        return -1;
    }
    if (size > 0xffffffffu || w->count >= 0xfffeu) {
        w->failed = true;
        errno = EFBIG;
        return -1;
    }
    const size_t name_len = strlen(name);
    const uint32_t hash = Com_Fnv32Bytes(COM_FNV32_OFFSET, name, name_len);
    if (writer_has_name(w, name, hash)) {
        errno = EEXIST;
        return -1;
    }
    /* Compute 8-byte payload alignment extra field (0 bytes if already aligned, else 4..11 bytes). */
    const uint64_t after_name = w->offset + 30u + name_len;
    const uint32_t rem = (uint32_t)(after_name & (ZIP_ALIGN_BYTES - 1u));
    uint16_t extra_len = 0;
    uint8_t extra[16] = {0};
    if (rem != 0) {
        const uint32_t need = ZIP_ALIGN_BYTES - rem;
        extra_len = (uint16_t)(need < 4u ? need + ZIP_ALIGN_BYTES : need);
        write_le16(extra, ZIP_ALIGN_EXTRA_TAG);
        write_le16(extra + 2, (uint16_t)(extra_len - 4u));
    }
    const uint64_t entry_total = 30u + name_len + extra_len + (uint64_t)size;
    if (w->offset > 0xffffffffu || w->offset + entry_total > 0xffffffffu) {
        w->failed = true;
        errno = EFBIG;
        return -1;
    }
    if (w->count == w->cap) {
        const size_t next = w->cap ? w->cap * 2u : 512u;
        ZipWriteEntry *grown = realloc(w->entries, next * sizeof *grown);
        if (!grown) {
            w->failed = true;
            errno = ENOMEM;
            return -1;
        }
        w->entries = grown;
        w->cap = next;
    }
    if ((w->count + 1u) * 10u >= w->hash_cap * 7u && !writer_rehash(w, w->hash_cap * 2u)) {
        w->failed = true;
        errno = ENOMEM;
        return -1;
    }
    char *copy = malloc(name_len + 1u);
    if (!copy) {
        w->failed = true;
        errno = ENOMEM;
        return -1;
    }
    memcpy(copy, name, name_len + 1u);

    const uint32_t crc = inst_zip_crc32(data, size);
    uint8_t hdr[30] = {0};
    write_le32(hdr + 0, 0x04034b50u); /* Local file header signature */
    write_le16(hdr + 4, 20u);         /* Version needed: 2.0 */
    write_le16(hdr + 6, 0x0800u);     /* UTF-8 filename flag */
    write_le16(hdr + 8, 0u);          /* Compression method: 0 (STORE) */
    write_le32(hdr + 14, crc);
    write_le32(hdr + 18, (uint32_t)size);
    write_le32(hdr + 22, (uint32_t)size);
    write_le16(hdr + 26, (uint16_t)name_len);
    write_le16(hdr + 28, extra_len);

    /* Each part is written only after the one before it. */
    bool written = fwrite(hdr, 1, sizeof hdr, w->file) == sizeof hdr;
    written = written && fwrite(name, 1, name_len, w->file) == name_len;
    if (written && extra_len) written = fwrite(extra, 1, extra_len, w->file) == extra_len;
    if (written && size) written = fwrite(data, 1, size, w->file) == size;
    if (!written) {
        const int saved = errno ? errno : EIO;
        free(copy);
        w->failed = true;
        errno = saved;
        return -1;
    }
    const size_t idx = w->count++;
    w->entries[idx] = (ZipWriteEntry){
        .name = copy,
        .name_len = (uint16_t)name_len,
        .name_hash = hash,
        .crc = crc,
        .size = (uint32_t)size,
        .local_offset = (uint32_t)w->offset,
    };
    const size_t mask = w->hash_cap - 1u;
    size_t pos = hash & mask;
    while (w->hash_slots[pos]) pos = (pos + 1u) & mask;
    w->hash_slots[pos] = (uint32_t)(idx + 1u);
    w->offset += entry_total;
    return 0;
}

size_t inst_zip_writer_count(const InstZipWriter *writer)
{
    return writer ? writer->count : 0;
}

void inst_zip_writer_abort(InstZipWriter *writer)
{
    if (!writer) return;
    if (writer->file) {
        if (fclose(writer->file) != 0) perror("zip: close");
        writer->file = nullptr;
    }
    if (writer->path && remove(writer->path) != 0) perror("zip: remove");
    writer_free_inner(writer);
}

int inst_zip_writer_finish(InstZipWriter *w, char *error, size_t capacity)
{
    if (!w) {
        fail(error, capacity, "null writer");
        errno = EINVAL;
        return -1;
    }
    if (w->failed || w->offset > 0xffffffffu) {
        fail(error, capacity, "archive write failed");
        inst_zip_writer_abort(w);
        errno = EIO;
        return -1;
    }
    const uint32_t cd_offset = (uint32_t)w->offset;
    uint64_t cd_size = 0;
    for (size_t i = 0; i < w->count; ++i) {
        const ZipWriteEntry *e = &w->entries[i];
        uint8_t cd[46] = {0};
        write_le32(cd + 0, 0x02014b50u); /* Central directory header signature */
        write_le16(cd + 4, 20u);         /* Version made by */
        write_le16(cd + 6, 20u);         /* Version needed */
        write_le16(cd + 8, 0x0800u);     /* UTF-8 filename flag */
        write_le16(cd + 10, 0u);         /* Method: 0 (STORE) */
        write_le32(cd + 16, e->crc);
        write_le32(cd + 20, e->size);
        write_le32(cd + 24, e->size);
        write_le16(cd + 28, e->name_len);
        write_le32(cd + 42, e->local_offset);
        if (fwrite(cd, 1, sizeof cd, w->file) != sizeof cd ||
            fwrite(e->name, 1, e->name_len, w->file) != e->name_len) {
            fail(error, capacity, "cannot write archive directory");
            inst_zip_writer_abort(w);
            errno = EIO;
            return -1;
        }
        cd_size += sizeof cd + e->name_len;
    }
    if (cd_size > 0xffffffffu || w->offset + cd_size + 22u > 0xffffffffu) {
        fail(error, capacity, "archive exceeds 4 GiB zip limit");
        inst_zip_writer_abort(w);
        errno = EFBIG;
        return -1;
    }
    uint8_t eocd[22] = {0};
    write_le32(eocd + 0, 0x06054b50u);
    write_le16(eocd + 8, (uint16_t)w->count);
    write_le16(eocd + 10, (uint16_t)w->count);
    write_le32(eocd + 12, (uint32_t)cd_size);
    write_le32(eocd + 16, cd_offset);
    int bad = fwrite(eocd, 1, sizeof eocd, w->file) != sizeof eocd || fflush(w->file);
#ifndef _WIN32
    if (!bad && fsync(fileno(w->file))) bad = 1;
#endif
    if (fclose(w->file)) bad = 1;
    w->file = nullptr;
    if (bad) {
        if (w->path && remove(w->path) != 0) perror("zip: remove");
        writer_free_inner(w);
        fail(error, capacity, "cannot finalize archive");
        errno = EIO;
        return -1;
    }
    writer_free_inner(w);
    return 0;
}
