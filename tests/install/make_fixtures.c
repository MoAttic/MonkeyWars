/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Deterministic host fixtures for installer, VFS and mod tests. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

enum {
    ROM_SIZE = 8 * 1024 * 1024,
    TRUNCATED_SIZE = 1024 * 1024,
    OVERSIZE_SIZE = 65 * 1024 * 1024,
    PATH_LIMIT = 4096
};

typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
} Buf;

static void buf_reserve(Buf *b, size_t extra) {
    if (b->len + extra <= b->cap) return;
    size_t ncap = b->cap ? b->cap * 2u : 4096u;
    while (ncap < b->len + extra) ncap *= 2u;
    uint8_t *p = realloc(b->data, ncap);
    if (!p) {
        (void)fprintf(stderr, "make_fixtures: out of memory\n");
        exit(1);
    }
    b->data = p;
    b->cap = ncap;
}

static void buf_append(Buf *b, const void *src, size_t n) {
    if (!n) return;
    buf_reserve(b, n);
    memcpy(b->data + b->len, src, n);
    b->len += n;
}

/* Appends the low bytes of a value, least significant first. */
static void buf_le(Buf *b, uint32_t v, size_t bytes) {
    for (size_t i = 0; i < bytes; ++i) {
        const uint8_t byte = (uint8_t)(v % 256u);
        buf_append(b, &byte, 1);
        v /= 256u;
    }
}

static void buf_u16(Buf *b, uint16_t v) {
    buf_le(b, v, 2);
}

static void buf_u32(Buf *b, uint32_t v) {
    buf_le(b, v, 4);
}

static void mkdir_p(const char *path) {
    char *copy = strdup(path);
    if (!copy) exit(1);
    for (char *p = copy + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            (void)mkdir(copy, 0755);
            *p = '/';
        }
    }
    (void)mkdir(copy, 0755);
    free(copy);
}

static void mkdir_parent(const char *path) {
    const char *slash = strrchr(path, '/');
    if (!slash || slash == path) return;
    const size_t n = (size_t)(slash - path);
    if (n >= PATH_LIMIT) {
        (void)fprintf(stderr, "make_fixtures: path too long: %s\n", path);
        exit(1);
    }
    char *dir = strndup(path, n);
    if (!dir) exit(1);
    mkdir_p(dir);
    free(dir);
}

static bool file_matches(const char *path, const uint8_t *data, size_t len) {
    FILE *in = fopen(path, "rb");
    if (!in) return false;
    uint8_t chunk[4096];
    size_t off = 0, n = 0;
    bool same = true;
    while (same && !feof(in) && !ferror(in)) {
        n = fread(chunk, 1, sizeof chunk, in);
        same = n <= len - off && memcmp(chunk, data + off, n) == 0;
        off += n;
    }
    same = same && off == len && !ferror(in);
    (void)fclose(in);
    return same;
}

static void write_file_if_changed(const char *path, const void *data, size_t len) {
    if (file_matches(path, data, len)) return;
    mkdir_parent(path);
    FILE *f = fopen(path, "wb");
    bool ok = f && (len == 0 || fwrite(data, 1, len, f) == len);
    if (f && fclose(f) != 0) ok = false;
    if (!ok) {
        (void)fprintf(stderr, "make_fixtures: write failed for %s: %s\n", path, strerror(errno));
        exit(1);
    }
}

/* ---- Minimal ZIP writer (STORED and DEFLATED) ---- */
typedef struct {
    char *name;
    uint16_t method;
    uint32_t crc;
    uint32_t comp_size;
    uint32_t uncomp_size;
    uint32_t lfh_offset;
} ZipEntryRec;

typedef struct {
    Buf out;
    ZipEntryRec *entries;
    size_t count;
    size_t cap;
} ZipWriter;

static void zip_add(ZipWriter *z, const char *name, const void *data, size_t len, bool compressed) {
    uint32_t crc = (uint32_t)crc32(0u, (const Bytef *)data, (uInt)len);
    uint16_t method = compressed ? 8u : 0u;
    uint8_t *payload = NULL;
    size_t payload_len = len;

    if (compressed) {
        z_stream strm;
        memset(&strm, 0, sizeof strm);
        if (deflateInit2(&strm, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
            (void)fprintf(stderr, "make_fixtures: deflateInit2 failed\n");
            exit(1);
        }
        size_t bound = (size_t)deflateBound(&strm, (uLong)len) + 64u;
        payload = malloc(bound);
        if (!payload) exit(1);
        strm.next_in = (Bytef *)(uintptr_t)data;
        strm.avail_in = (uInt)len;
        strm.next_out = payload;
        strm.avail_out = (uInt)bound;
        int rc = deflate(&strm, Z_FINISH);
        if (rc != Z_STREAM_END) {
            (void)fprintf(stderr, "make_fixtures: deflate failed (%d)\n", rc);
            exit(1);
        }
        payload_len = (size_t)strm.total_out;
        (void)deflateEnd(&strm);
    }

    uint32_t lfh_offset = (uint32_t)z->out.len;
    size_t nlen = strlen(name);
    buf_u32(&z->out, 0x04034b50u);
    buf_u16(&z->out, 20u);
    buf_u16(&z->out, 0u);
    buf_u16(&z->out, method);
    buf_u16(&z->out, 0u);
    buf_u16(&z->out, 0x0021u);
    buf_u32(&z->out, crc);
    buf_u32(&z->out, (uint32_t)payload_len);
    buf_u32(&z->out, (uint32_t)len);
    buf_u16(&z->out, (uint16_t)nlen);
    buf_u16(&z->out, 0u);
    buf_append(&z->out, name, nlen);
    buf_append(&z->out, compressed ? (const void *)payload : data, payload_len);
    free(payload);

    if (z->count == z->cap) {
        z->cap = z->cap ? z->cap * 2u : 16u;
        ZipEntryRec *grown = realloc(z->entries, z->cap * sizeof *z->entries);
        if (!grown) exit(1);
        z->entries = grown;
    }
    char *copy = strdup(name);
    if (!copy) exit(1);
    z->entries[z->count++] = (ZipEntryRec){
        .name = copy,
        .method = method,
        .crc = crc,
        .comp_size = (uint32_t)payload_len,
        .uncomp_size = (uint32_t)len,
        .lfh_offset = lfh_offset,
    };
}

static void zip_finish(ZipWriter *z) {
    uint32_t cd_offset = (uint32_t)z->out.len;
    for (size_t i = 0; i < z->count; ++i) {
        ZipEntryRec *e = &z->entries[i];
        size_t nlen = strlen(e->name);
        buf_u32(&z->out, 0x02014b50u);
        buf_u16(&z->out, 20u);
        buf_u16(&z->out, 20u);
        buf_u16(&z->out, 0u);
        buf_u16(&z->out, e->method);
        buf_u16(&z->out, 0u);
        buf_u16(&z->out, 0x0021u);
        buf_u32(&z->out, e->crc);
        buf_u32(&z->out, e->comp_size);
        buf_u32(&z->out, e->uncomp_size);
        buf_u16(&z->out, (uint16_t)nlen);
        buf_u16(&z->out, 0u);
        buf_u16(&z->out, 0u);
        buf_u16(&z->out, 0u);
        buf_u16(&z->out, 0u);
        buf_u32(&z->out, 0u);
        buf_u32(&z->out, e->lfh_offset);
        buf_append(&z->out, e->name, nlen);
        free(e->name);
    }
    uint32_t cd_size = (uint32_t)z->out.len - cd_offset;
    buf_u32(&z->out, 0x06054b50u);
    buf_u16(&z->out, 0u);
    buf_u16(&z->out, 0u);
    buf_u16(&z->out, (uint16_t)z->count);
    buf_u16(&z->out, (uint16_t)z->count);
    buf_u32(&z->out, cd_size);
    buf_u32(&z->out, cd_offset);
    buf_u16(&z->out, 0u);
    free(z->entries);
    z->entries = NULL;
    z->count = z->cap = 0;
}

/* ---- Deterministic PRNG (SplitMix64) ---- */
static void fill_seeded(uint8_t *dst, size_t size, uint64_t seed) {
    uint64_t state = seed * 0x9e3779b97f4a7c15ULL + 0xbf58476d1ce4e5b9ULL;
    size_t i = 0;
    while (i < size) {
        state += 0x9e3779b97f4a7c15ULL;
        uint64_t z = state;
        z = (z ^ (z >> 30u)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27u)) * 0x94d049bb133111ebULL;
        z = z ^ (z >> 31u);
        size_t chunk = size - i < 8u ? size - i : 8u;
        for (size_t k = 0; k < chunk; ++k) {
            dst[i + k] = (uint8_t)((z >> (k * 8u)) & 0xffu);
        }
        i += chunk;
    }
}

static uint8_t *make_rom_image(uint64_t seed, const char *title, const char *cart, uint8_t rev, size_t size) {
    uint8_t *data = malloc(size);
    if (!data) exit(1);
    fill_seeded(data, size, seed);
    data[0] = 0x80;
    data[1] = 0x37;
    data[2] = 0x12;
    data[3] = 0x40;
    memset(data + 0x20, ' ', 20);
    for (size_t i = 0; i < 20 && title[i]; ++i) data[0x20 + i] = (uint8_t)title[i];
    memcpy(data + 0x3b, cart, 4);
    data[0x3f] = rev;
    return data;
}

static int usage(void) {
    (void)fprintf(stderr, "usage: make_fixtures fake-rom --kind KIND --out FILE\n");
    return 2;
}

static int cmd_fake_rom(int argc, char **argv) {
    const char *kind = NULL;
    const char *out_path = NULL;
    for (int i = 0; i < argc; ++i) {
        if (strcmp(argv[i], "--kind") == 0 && i + 1 < argc) {
            kind = argv[++i];
        } else if (strcmp(argv[i], "--out") == 0 && i + 1 < argc) {
            out_path = argv[++i];
        } else {
            return usage();
        }
    }
    if (!kind || !out_path) return usage();

    if (strcmp(kind, "oversize") == 0) {
        uint8_t *good = make_rom_image(1, "RAGEWARS FAKE", "NRWE", 1, 64);
        mkdir_parent(out_path);
        FILE *f = fopen(out_path, "wb");
        bool ok = f && fwrite(good, 1, 64, f) == 64 && fflush(f) == 0 && ftruncate(fileno(f), OVERSIZE_SIZE) == 0;
        if (f && fclose(f) != 0) ok = false;
        free(good);
        if (!ok) {
            (void)fprintf(stderr, "make_fixtures: failed writing oversize fixture\n");
            return 1;
        }
        return 0;
    }

    if (strcmp(kind, "good") == 0) {
        uint8_t *d = make_rom_image(1, "RAGEWARS FAKE", "NRWE", 1, ROM_SIZE);
        write_file_if_changed(out_path, d, ROM_SIZE);
        free(d);
    } else if (strcmp(kind, "alt") == 0) {
        uint8_t *d = make_rom_image(2, "RAGEWARS FAKE", "NRWE", 1, ROM_SIZE);
        write_file_if_changed(out_path, d, ROM_SIZE);
        free(d);
    } else if (strcmp(kind, "v64") == 0) {
        uint8_t *d = make_rom_image(1, "RAGEWARS FAKE", "NRWE", 1, ROM_SIZE);
        for (size_t i = 0; i < ROM_SIZE; i += 2) {
            uint8_t t = d[i];
            d[i] = d[i + 1];
            d[i + 1] = t;
        }
        write_file_if_changed(out_path, d, ROM_SIZE);
        free(d);
    } else if (strcmp(kind, "n64") == 0) {
        uint8_t *d = make_rom_image(1, "RAGEWARS FAKE", "NRWE", 1, ROM_SIZE);
        for (size_t i = 0; i < ROM_SIZE; i += 4) {
            uint8_t a = d[i], b = d[i + 1], c = d[i + 2], e = d[i + 3];
            d[i] = e;
            d[i + 1] = c;
            d[i + 2] = b;
            d[i + 3] = a;
        }
        write_file_if_changed(out_path, d, ROM_SIZE);
        free(d);
    } else if (strcmp(kind, "pal") == 0) {
        uint8_t *d = make_rom_image(3, "RAGEWARS FAKE", "NRWP", 0, ROM_SIZE);
        write_file_if_changed(out_path, d, ROM_SIZE);
        free(d);
    } else if (strcmp(kind, "other-game") == 0) {
        uint8_t *d = make_rom_image(4, "SOME OTHER GAME", "NXXE", 0, ROM_SIZE);
        write_file_if_changed(out_path, d, ROM_SIZE);
        free(d);
    } else if (strcmp(kind, "truncated") == 0) {
        uint8_t *d = make_rom_image(1, "RAGEWARS FAKE", "NRWE", 1, TRUNCATED_SIZE);
        write_file_if_changed(out_path, d, TRUNCATED_SIZE);
        free(d);
    } else if (strcmp(kind, "game2") == 0) {
        uint8_t *d = make_rom_image(7, "FAKE GAME TWO", "NG2E", 0, ROM_SIZE);
        write_file_if_changed(out_path, d, ROM_SIZE);
        free(d);
    } else if (strcmp(kind, "noise") == 0) {
        uint8_t *d = malloc(ROM_SIZE);
        if (!d) exit(1);
        fill_seeded(d, ROM_SIZE, 5);
        write_file_if_changed(out_path, d, ROM_SIZE);
        free(d);
    } else if (strcmp(kind, "badzip") == 0) {
        uint8_t d[1024];
        memset(d, 0, sizeof d);
        d[0] = 'P';
        d[1] = 'K';
        d[2] = 3;
        d[3] = 4;
        write_file_if_changed(out_path, d, sizeof d);
    } else if (strncmp(kind, "zip", 3) == 0) {
        uint8_t *rom = make_rom_image(1, "RAGEWARS FAKE", "NRWE", 1, ROM_SIZE);
        ZipWriter zw = {0};
        if (strcmp(kind, "zip") == 0) {
            zip_add(&zw, "dumps/", "", 0, false);
            zip_add(&zw, "__MACOSX/._rom.z64", "junk", 4, false);
            zip_add(&zw, "dumps/rom.z64", rom, ROM_SIZE, true);
        } else if (strcmp(kind, "zipstored") == 0 || strcmp(kind, "zipcrc") == 0) {
            zip_add(&zw, "rom.z64", rom, ROM_SIZE, false);
        } else if (strcmp(kind, "zipmulti") == 0) {
            zip_add(&zw, "a.z64", rom, ROM_SIZE, true);
            zip_add(&zw, "b.z64", rom, ROM_SIZE, true);
        } else if (strcmp(kind, "zipnested") == 0) {
            ZipWriter inner = {0};
            zip_add(&inner, "rom.z64", rom, ROM_SIZE, true);
            zip_finish(&inner);
            zip_add(&zw, "inner.zip", inner.out.data, inner.out.len, false);
            free(inner.out.data);
        } else if (strcmp(kind, "zipempty") == 0) {
            /* no entries */
        } else {
            (void)fprintf(stderr, "make_fixtures: unknown kind %s\n", kind);
            free(rom);
            return 2;
        }
        zip_finish(&zw);
        if (strcmp(kind, "zipcrc") == 0 && zw.out.len > 4196) {
            zw.out.data[100 + 4096] ^= 0xffu;
        }
        write_file_if_changed(out_path, zw.out.data, zw.out.len);
        free(zw.out.data);
        free(rom);
    } else {
        (void)fprintf(stderr, "make_fixtures: unknown kind %s\n", kind);
        return 2;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        (void)fprintf(stderr, "usage: make_fixtures fake-rom ...\n");
        return 2;
    }
    if (strcmp(argv[1], "fake-rom") == 0) return cmd_fake_rom(argc - 2, argv + 2);
    (void)fprintf(stderr, "make_fixtures: unknown command %s\n", argv[1]);
    return 2;
}
