/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Shared fixture: checks, a throwaway user tree below the working directory, a STORE .pk3 writer
 * and a PNG encoder. */
#ifndef ASSETS_ROUNDTRIP_FIXTURE_H
#define ASSETS_ROUNDTRIP_FIXTURE_H

#include "../test_text.h"
#include <ftw.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int failures;
static int checks;

static inline void check_at(int ok, const char *what, const char *file, int line) {
    checks++;
    if (ok) {
        return;
    }
    (void)fprintf(stderr, "%s:%d: %s\n", file, line, what);
    failures++;
}
#define CHECK(x) check_at((x) ? 1 : 0, #x, __FILE__, __LINE__)

static inline void *must_alloc(size_t size) {
    void *p = calloc(size ? size : 1U, 1U);
    if (!p) {
        abort();
    }
    return p;
}

static inline void put_le16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8U);
}

static inline void put_le32(uint8_t *p, uint32_t v) {
    put_le16(p, v);
    put_le16(p + 2, v >> 16U);
}

static inline void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24U);
    p[1] = (uint8_t)(v >> 16U);
    p[2] = (uint8_t)(v >> 8U);
    p[3] = (uint8_t)v;
}

static inline uint32_t crc32_of(const void *data, size_t size) {
    const uint8_t *bytes = data;
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; i < size; ++i) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1U) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }
    return ~crc;
}

/* ---- tree ---- */

typedef struct {
    char path[64];
} Tree;

static inline Tree tree_make(void) {
    Tree tree = {"roundtrip_XXXXXX"};
    if (!mkdtemp(tree.path)) {
        perror("mkdtemp");
        exit(2);
    }
    return tree;
}

static inline int tree_remove_entry(const char *path, const struct stat *info, int flag,
                                    struct FTW *walk) {
    (void)info;
    (void)flag;
    (void)walk;
    return remove(path);
}

static inline void tree_drop(const Tree *tree) {
    CHECK(nftw(tree->path, tree_remove_entry, 16, FTW_DEPTH | FTW_PHYS) == 0);
}

/* The full name of rel below the tree, with every directory above it created. */
static inline void tree_path(const Tree *tree, const char *rel, char *full, size_t capacity) {
    const int n = snprintf(full, capacity, "%s/%s", tree->path, rel);
    if (n < 0 || (size_t)n >= capacity) {
        abort();
    }
    for (char *slash = strchr(full + strlen(tree->path) + 1U, '/'); slash;
         slash = strchr(slash + 1, '/')) {
        *slash = '\0';
        (void)mkdir(full, 0700);
        *slash = '/';
    }
}

static inline void save_file(const char *path, const void *data, size_t size) {
    Test_Remove(path);
    FILE *file = fopen(path, "wb");
    if (!file || (size && fwrite(data, 1, size, file) != size) || fclose(file) != 0) {
        perror(path);
        exit(2);
    }
}

static inline void tree_write(const Tree *tree, const char *rel, const void *data, size_t size) {
    char full[1024];
    tree_path(tree, rel, full, sizeof full);
    save_file(full, data, size);
}

/* ---- pk3 ---- */

typedef struct {
    const char *name;
    size_t name_len; /* 0: strlen(name). Set it to carry an embedded NUL. */
    const void *data;
    size_t size;
} Entry;

static inline size_t entry_name_len(const Entry *e) {
    return e->name_len ? e->name_len : strlen(e->name);
}

/* A STORE archive in memory. *size receives its length. */
static inline uint8_t *pk3_build(const Entry *entries, size_t count, size_t *size) {
    size_t total = 22U;
    for (size_t i = 0; i < count; ++i) {
        total += 76U + 2U * entry_name_len(&entries[i]) + entries[i].size;
    }
    uint8_t *out = must_alloc(total);
    size_t *local = must_alloc((count + 1U) * sizeof *local);
    size_t at = 0;
    for (size_t i = 0; i < count; ++i) {
        const Entry *e = &entries[i];
        const size_t n = entry_name_len(e);
        uint8_t *h = out + at;
        local[i] = at;
        put_le32(h, 0x04034B50U);
        put_le16(h + 26, (uint32_t)n);
        memcpy(h + 30, e->name, n);
        if (e->size) {
            memcpy(h + 30 + n, e->data, e->size);
        }
        at += 30U + n + e->size;
    }
    const size_t directory = at;
    for (size_t i = 0; i < count; ++i) {
        const Entry *e = &entries[i];
        const size_t n = entry_name_len(e);
        uint8_t *h = out + at;
        put_le32(h, 0x02014B50U);
        put_le32(h + 16, crc32_of(e->data, e->size));
        put_le32(h + 20, (uint32_t)e->size);
        put_le32(h + 24, (uint32_t)e->size);
        put_le16(h + 28, (uint32_t)n);
        put_le32(h + 42, (uint32_t)local[i]);
        memcpy(h + 46, e->name, n);
        at += 46U + n;
    }
    put_le32(out + at, 0x06054B50U);
    put_le16(out + at + 8, (uint32_t)count);
    put_le16(out + at + 10, (uint32_t)count);
    put_le32(out + at + 12, (uint32_t)(at - directory));
    put_le32(out + at + 16, (uint32_t)directory);
    free(local);
    *size = at + 22U;
    return out;
}

static inline void tree_pk3(const Tree *tree, const char *rel, const Entry *entries, size_t count) {
    size_t size = 0;
    uint8_t *bytes = pk3_build(entries, count, &size);
    tree_write(tree, rel, bytes, size);
    free(bytes);
}

/* ---- png ---- */

static inline void png_chunk(uint8_t *out, size_t *at, const char *type, const void *body,
                             size_t size) {
    put_be32(out + *at, (uint32_t)size);
    memcpy(out + *at + 4, type, 4);
    if (size) {
        memcpy(out + *at + 8, body, size);
    }
    put_be32(out + *at + 8 + size, crc32_of(out + *at + 4, size + 4U));
    *at += 12U + size;
}

typedef struct {
    uint32_t width, height;
    uint8_t depth, ctype, interlace;
    const uint8_t *palette; /* PLTE body */
    size_t palette_size;
    const uint8_t *trns;
    size_t trns_size;
    const uint8_t *scan; /* filtered scanlines, each led by its filter byte */
    size_t scan_size;
    size_t idat_step; /* bytes per IDAT chunk, 0 for one chunk */
} PngSpec;

/* A PNG with stored deflate blocks. */
static inline uint8_t *png_build(const PngSpec *spec, size_t *size) {
    enum { BLOCK = 65535 };
    const size_t blocks = spec->scan_size / BLOCK + 1U;
    const size_t zsize = 2U + blocks * 5U + spec->scan_size + 4U;
    uint8_t *zlib = must_alloc(zsize);
    zlib[0] = 0x78;
    zlib[1] = 0x01;
    size_t z = 2;
    size_t done = 0;
    for (size_t b = 0; b < blocks; ++b) {
        const size_t len = spec->scan_size - done > BLOCK ? BLOCK : spec->scan_size - done;
        zlib[z++] = (uint8_t)(b + 1U == blocks);
        put_le16(zlib + z, (uint32_t)len);
        put_le16(zlib + z + 2, (uint32_t)~len);
        z += 4;
        if (len) {
            memcpy(zlib + z, spec->scan + done, len);
        }
        z += len;
        done += len;
    }
    z += 4; /* the checksum, which the decoder does not read */
    const size_t step = spec->idat_step ? spec->idat_step : z;
    uint8_t *out =
        must_alloc(64U + spec->palette_size + spec->trns_size + z + (z / step + 1U) * 12U + 64U);
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    memcpy(out, signature, 8);
    size_t at = 8;
    uint8_t header[13] = {0};
    put_be32(header, spec->width);
    put_be32(header + 4, spec->height);
    header[8] = spec->depth;
    header[9] = spec->ctype;
    header[12] = spec->interlace;
    png_chunk(out, &at, "IHDR", header, sizeof header);
    if (spec->palette_size) {
        png_chunk(out, &at, "PLTE", spec->palette, spec->palette_size);
    }
    if (spec->trns_size) {
        png_chunk(out, &at, "tRNS", spec->trns, spec->trns_size);
    }
    for (size_t sent = 0; sent < z; sent += step) {
        png_chunk(out, &at, "IDAT", zlib + sent, z - sent < step ? z - sent : step);
    }
    png_chunk(out, &at, "IEND", nullptr, 0);
    free(zlib);
    *size = at;
    return out;
}

/* A 1x1 opaque gray image of the given value: the marker that tells which layer answered. */
static inline uint8_t *png_marker(uint8_t value, size_t *size) {
    const uint8_t scan[2] = {0, value};
    return png_build(&(PngSpec){.width = 1, .height = 1, .depth = 8, .scan = scan, .scan_size = 2},
                     size);
}

#endif
