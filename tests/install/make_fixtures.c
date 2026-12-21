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

enum { ROM_SIZE = 8 * 1024 * 1024 };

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
        fprintf(stderr, "make_fixtures: out of memory\n");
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

static void buf_u16(Buf *b, uint16_t v) {
    uint8_t tmp[2] = {(uint8_t)(v & 0xffu), (uint8_t)((v >> 8) & 0xffu)};
    buf_append(b, tmp, 2);
}

static void buf_u32(Buf *b, uint32_t v) {
    uint8_t tmp[4] = {(uint8_t)(v & 0xffu), (uint8_t)((v >> 8) & 0xffu),
                      (uint8_t)((v >> 16) & 0xffu), (uint8_t)((v >> 24) & 0xffu)};
    buf_append(b, tmp, 4);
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
    size_t n = (size_t)(slash - path);
    char *dir = malloc(n + 1u);
    if (!dir) exit(1);
    memcpy(dir, path, n);
    dir[n] = '\0';
    mkdir_p(dir);
    free(dir);
}

static uint8_t *read_file_all(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "make_fixtures: cannot open %s: %s\n", path, strerror(errno));
        exit(1);
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz < 0) exit(1);
    rewind(f);
    uint8_t *buf = malloc((size_t)sz + 1u);
    if (!buf) exit(1);
    if (sz > 0 && fread(buf, 1, (size_t)sz, f) != (size_t)sz) exit(1);
    buf[sz] = 0;
    fclose(f);
    *out_len = (size_t)sz;
    return buf;
}

static void write_file_if_changed(const char *path, const void *data, size_t len) {
    FILE *in = fopen(path, "rb");
    if (in) {
        fseek(in, 0, SEEK_END);
        long sz = ftell(in);
        if (sz == (long)len) {
            rewind(in);
            uint8_t *cur = malloc(len + 1u);
            if (cur && (len == 0 || fread(cur, 1, len, in) == len) && memcmp(cur, data, len) == 0) {
                free(cur);
                fclose(in);
                return;
            }
            free(cur);
        }
        fclose(in);
    }
    mkdir_parent(path);
    FILE *f = fopen(path, "wb");
    if (!f || (len > 0 && fwrite(data, 1, len, f) != len) || fclose(f) != 0) {
        fprintf(stderr, "make_fixtures: write failed for %s: %s\n", path, strerror(errno));
        exit(1);
    }
}

static void write_text(const char *root, const char *rel, const char *text) {
    char path[4096];
    snprintf(path, sizeof path, "%s/%s", root, rel);
    write_file_if_changed(path, text, strlen(text));
}

static void write_bytes(const char *root, const char *rel, const void *data, size_t len) {
    char path[4096];
    snprintf(path, sizeof path, "%s/%s", root, rel);
    write_file_if_changed(path, data, len);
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
            fprintf(stderr, "make_fixtures: deflateInit2 failed\n");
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
            fprintf(stderr, "make_fixtures: deflate failed (%d)\n", rc);
            exit(1);
        }
        payload_len = (size_t)strm.total_out;
        deflateEnd(&strm);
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
        z->entries = realloc(z->entries, z->cap * sizeof *z->entries);
        if (!z->entries) exit(1);
    }
    z->entries[z->count++] = (ZipEntryRec){
        .name = strdup(name),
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
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
        z = z ^ (z >> 31);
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
    size_t tlen = strlen(title);
    if (tlen > 20) tlen = 20;
    memcpy(data + 0x20, title, tlen);
    memcpy(data + 0x3b, cart, 4);
    data[0x3f] = rev;
    return data;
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
            fprintf(stderr, "usage: make_fixtures fake-rom --kind KIND --out FILE\n");
            return 2;
        }
    }
    if (!kind || !out_path) {
        fprintf(stderr, "usage: make_fixtures fake-rom --kind KIND --out FILE\n");
        return 2;
    }

    if (strcmp(kind, "oversize") == 0) {
        uint8_t *good = make_rom_image(1, "RAGEWARS FAKE", "NRWE", 1, 64);
        mkdir_parent(out_path);
        FILE *f = fopen(out_path, "wb");
        if (!f || fwrite(good, 1, 64, f) != 64 || fflush(f) != 0 ||
            ftruncate(fileno(f), 65 * 1024 * 1024) != 0 || fclose(f) != 0) {
            fprintf(stderr, "make_fixtures: failed writing oversize fixture\n");
            free(good);
            return 1;
        }
        free(good);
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
        uint8_t *d = make_rom_image(1, "RAGEWARS FAKE", "NRWE", 1, 1024 * 1024);
        write_file_if_changed(out_path, d, 1024 * 1024);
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
        } else if (strcmp(kind, "zipstored") == 0) {
            zip_add(&zw, "rom.z64", rom, ROM_SIZE, false);
        } else if (strcmp(kind, "zipcrc") == 0) {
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
            fprintf(stderr, "make_fixtures: unknown kind %s\n", kind);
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
        fprintf(stderr, "make_fixtures: unknown kind %s\n", kind);
        return 2;
    }
    return 0;
}

static int cmd_vfs(int argc, char **argv) {
    if (argc != 1) {
        fprintf(stderr, "usage: make_fixtures vfs OUT_DIR\n");
        return 2;
    }
    char out[4096];
    snprintf(out, sizeof out, "%s/user", argv[0]);
    mkdir_p(out);

    write_text(out, "base/common.txt", "base");
    write_text(out, "base/only-base.txt", "base-only");
    write_text(out, "base/sub/deep.txt", "base-deep");
    write_text(out, "base/rom.z64", "BASEROM");
    write_text(out, "mods/m1/common.txt", "loose");
    write_text(out, "mods/m1/loose-only.txt", "loose-only");

    Buf big = {0};
    for (int i = 0; i < 20000; ++i) {
        char line[32];
        int n = snprintf(line, sizeof line, "line %d\n", i);
        buf_append(&big, line, (size_t)n);
    }
    {
        ZipWriter z = {0};
        zip_add(&z, "common.txt", "pk10", 4, true);
        zip_add(&z, "pack10.txt", "p10", 3, true);
        zip_add(&z, "sub/deep.txt", "pk10-deep", 9, true);
        zip_add(&z, "big.txt", big.data, big.len, true);
        zip_add(&z, "../evil.txt", "escape", 6, true);
        zip_add(&z, "dir/", "", 0, false);
        zip_finish(&z);
        write_bytes(out, "mods/m1/10-a.pk3", z.out.data, z.out.len);
        free(z.out.data);
    }
    free(big.data);

    {
        ZipWriter z = {0};
        zip_add(&z, "pack10.txt", "p20", 3, true);
        zip_add(&z, "only20.txt", "only20", 6, true);
        zip_finish(&z);
        write_bytes(out, "mods/m1/20-b.zip", z.out.data, z.out.len);
        free(z.out.data);
    }
    write_text(out, "mods/m1/30-junk.pk3", "this is not a zip");
    write_text(out, "mods/m1/notes.txt", "not a pack");
    write_text(out, "mods/m2/rom.z64", "MODROM");
    {
        ZipWriter z = {0};
        zip_add(&z, "rom.z64", "PACKROM", 7, true);
        zip_finish(&z);
        write_bytes(out, "mods/m3/30.pk3", z.out.data, z.out.len);
        free(z.out.data);
    }
    {
        ZipWriter z = {0};
        zip_add(&z, "x.txt", "abcdefghij", 10, false);
        zip_finish(&z);
        const char *needle = "abcdefghij";
        for (size_t i = 0; i + 10 <= z.out.len; ++i) {
            if (memcmp(z.out.data + i, needle, 10) == 0) {
                z.out.data[i] ^= 1u;
                break;
            }
        }
        write_bytes(out, "mods/m4/1.pk3", z.out.data, z.out.len);
        free(z.out.data);
    }
    return 0;
}

static void buf_u32be(Buf *b, uint32_t v) {
    uint8_t p[4] = {(uint8_t)(v >> 24), (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v};
    buf_append(b, p, 4);
}

static void png_chunk(Buf *b, const char *type, const uint8_t *data, size_t len) {
    buf_u32be(b, (uint32_t)len);
    buf_append(b, type, 4);
    buf_append(b, data, len);
    uint32_t crc = (uint32_t)crc32(0u, (const Bytef *)type, 4u);
    crc = (uint32_t)crc32(crc, data, (uInt)len);
    buf_u32be(b, crc);
}

/* A solid RGBA PNG of w by h pixels. */
static void make_png(Buf *b, uint32_t w, uint32_t h, uint8_t r, uint8_t g, uint8_t bl) {
    size_t row = 1u + (size_t)w * 4u, raw_len = row * h;
    uint8_t *raw = calloc(raw_len, 1);
    for (uint32_t y = 0; y < h; ++y)
        for (uint32_t x = 0; x < w; ++x) {
            uint8_t *px = raw + y * row + 1u + (size_t)x * 4u;
            px[0] = r; px[1] = g; px[2] = bl; px[3] = 255;
        }
    uLongf packed_len = compressBound((uLong)raw_len);
    uint8_t *packed = malloc(packed_len);
    if (!raw || !packed || compress(packed, &packed_len, raw, (uLong)raw_len) != Z_OK) {
        fprintf(stderr, "make_png failed\n");
        exit(1);
    }
    uint8_t ihdr[13] = {0};
    ihdr[0] = (uint8_t)(w >> 24); ihdr[1] = (uint8_t)(w >> 16); ihdr[2] = (uint8_t)(w >> 8); ihdr[3] = (uint8_t)w;
    ihdr[4] = (uint8_t)(h >> 24); ihdr[5] = (uint8_t)(h >> 16); ihdr[6] = (uint8_t)(h >> 8); ihdr[7] = (uint8_t)h;
    ihdr[8] = 8; ihdr[9] = 6;
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'};
    buf_append(b, signature, 8);
    png_chunk(b, "IHDR", ihdr, sizeof ihdr);
    png_chunk(b, "IDAT", packed, packed_len);
    png_chunk(b, "IEND", (const uint8_t *)"", 0);
    free(raw);
    free(packed);
}

/* One mesh a node: the vertices are shared, each node reads its own triangle list. */
typedef struct {
    const float (*pos)[3];
    unsigned vertices;
    const float (*uv)[2]; /* NULL for none */
    unsigned primitives;
    const uint16_t *index[2];
    unsigned index_count[2];
    const char *node_name[2];
    const char *node_extra; /* JSON members put in the first node, such as "scale":[2,2,2], */
    unsigned mode;          /* 0 for triangles */
} GlbSpec;

static void make_glb(Buf *out, const GlbSpec *s) {
    Buf bin = {0};
    char json[8192];
    size_t n = 0;
    buf_append(&bin, s->pos, (size_t)s->vertices * 12u);
    size_t uv_at = bin.len;
    if (s->uv) buf_append(&bin, s->uv, (size_t)s->vertices * 8u);
    size_t index_at[2] = {0, 0};
    for (unsigned p = 0; p < s->primitives; ++p) {
        while (bin.len % 4u) buf_append(&bin, "", 1);
        index_at[p] = bin.len;
        buf_append(&bin, s->index[p], (size_t)s->index_count[p] * 2u);
    }
    while (bin.len % 4u) buf_append(&bin, "", 1);
    n += (size_t)snprintf(json + n, sizeof json - n, "{\"asset\":{\"version\":\"2.0\"},\"scene\":0,\"scenes\":[{\"nodes\":[0%s]}],\"nodes\":[",
                          s->primitives > 1 ? ",1" : "");
    for (unsigned p = 0; p < s->primitives; ++p)
        n += (size_t)snprintf(json + n, sizeof json - n, "%s{%s\"name\":\"%s\",\"mesh\":%u}", p ? "," : "",
                              p ? "" : (s->node_extra ? s->node_extra : ""), s->node_name[p], p);
    n += (size_t)snprintf(json + n, sizeof json - n, "],\"meshes\":[");
    for (unsigned p = 0; p < s->primitives; ++p)
        n += (size_t)snprintf(json + n, sizeof json - n,
                              "%s{\"primitives\":[{\"attributes\":{\"POSITION\":0%s},\"indices\":%u,\"mode\":%u}]}", p ? "," : "",
                              s->uv ? ",\"TEXCOORD_0\":1" : "", 1u + (s->uv ? 1u : 0u) + p, s->mode ? s->mode : 4u);
    n += (size_t)snprintf(json + n, sizeof json - n, "],\"accessors\":[{\"bufferView\":0,\"componentType\":5126,\"count\":%u,\"type\":\"VEC3\"}",
                          s->vertices);
    unsigned view = 1;
    if (s->uv)
        n += (size_t)snprintf(json + n, sizeof json - n, ",{\"bufferView\":%u,\"componentType\":5126,\"count\":%u,\"type\":\"VEC2\"}", view++, s->vertices);
    for (unsigned p = 0; p < s->primitives; ++p)
        n += (size_t)snprintf(json + n, sizeof json - n, ",{\"bufferView\":%u,\"componentType\":5123,\"count\":%u,\"type\":\"SCALAR\"}", view++, s->index_count[p]);
    n += (size_t)snprintf(json + n, sizeof json - n, "],\"bufferViews\":[{\"buffer\":0,\"byteOffset\":0,\"byteLength\":%u}", s->vertices * 12u);
    if (s->uv)
        n += (size_t)snprintf(json + n, sizeof json - n, ",{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%u}", uv_at, s->vertices * 8u);
    for (unsigned p = 0; p < s->primitives; ++p)
        n += (size_t)snprintf(json + n, sizeof json - n, ",{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%u}", index_at[p], s->index_count[p] * 2u);
    n += (size_t)snprintf(json + n, sizeof json - n, "],\"buffers\":[{\"byteLength\":%zu}]}", bin.len);
    while (n % 4u) json[n++] = ' ';
    buf_u32(out, 0x46546C67u);
    buf_u32(out, 2u);
    buf_u32(out, (uint32_t)(12u + 8u + n + 8u + bin.len));
    buf_u32(out, (uint32_t)n);
    buf_u32(out, 0x4E4F534Au);
    buf_append(out, json, n);
    buf_u32(out, (uint32_t)bin.len);
    buf_u32(out, 0x004E4942u);
    buf_append(out, bin.data, bin.len);
    free(bin.data);
}

static const float PRISM[8][3] = {{-1.0f, -0.5f, -2.0f}, {1.0f, -0.5f, -2.0f}, {1.0f, 0.5f, -2.0f}, {-1.0f, 0.5f, -2.0f},
                                  {-1.0f, -0.5f, 2.0f},  {1.0f, -0.5f, 2.0f},  {1.0f, 0.5f, 2.0f},  {-1.0f, 0.5f, 2.0f}};
static const float PRISM_UV[8][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0}, {1, 0}, {1, 1}, {0, 1}};
/* Four quads, each as two triangles: 8 triangles. */
static const uint16_t PRISM_INDEX[24] = {0, 1, 2, 0, 2, 3, 4, 7, 6, 4, 6, 5, 0, 4, 5, 0, 5, 1, 3, 2, 6, 3, 6, 7};
static const float TWO_BONES[6][3] = {{-10, 0, -10}, {10, 0, -10}, {0, 30, 10}, {-6, 30, -6}, {6, 30, -6}, {0, 46, 6}};
static const uint16_t BONE_0[3] = {0, 1, 2};
static const uint16_t BONE_1[3] = {3, 4, 5};
static const float ONE_TRI[3][3] = {{0, 0, 0}, {1, 0, 0}, {0, 1, 0}};
static const float FAR_TRI[3][3] = {{0, 0, 0}, {50000, 0, 0}, {0, 1, 0}};
static const uint16_t ONE_INDEX[3] = {0, 1, 2};
static const uint16_t BAD_INDEX[3] = {0, 1, 99};

static void write_glb(const char *root, const char *path, const GlbSpec *spec) {
    Buf b = {0};
    make_glb(&b, spec);
    write_bytes(root, path, b.data, b.len);
    free(b.data);
}

static const GlbSpec PRISM_SPEC = {.pos = PRISM, .vertices = 8, .uv = PRISM_UV, .primitives = 1, .index = {PRISM_INDEX},
                                   .index_count = {24}, .node_name = {"weapon"}};
static const GlbSpec TWO_BONE_SPEC = {.pos = TWO_BONES, .vertices = 6, .primitives = 2, .index = {BONE_0, BONE_1},
                                      .index_count = {3, 3}, .node_name = {"bone_0", "bone_1"}};

static int cmd_mods(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: make_fixtures mods SAMPLE_DIR OUT_DIR\n");
        return 2;
    }
    const char *sample = argv[0];
    const char *user = argv[1];
    char base[4096], arcade[4096], spare[4096], src[4096];
    snprintf(base, sizeof base, "%s/packs/active", user);
    snprintf(arcade, sizeof arcade, "%s/mods/Arcade", user);
    snprintf(spare, sizeof spare, "%s/mods/Spare", user);
    mkdir_p(base);
    mkdir_p(arcade);
    mkdir_p(spare);

    const char *level = "levels/1/arena.bin";
    const char *character = "characters/2/model.bin";
    const char *weapon = "weapons/3/model.bin";

    write_text(base, level, "bl");
    write_text(base, character, "bc");
    write_text(base, weapon, "bw");
    write_text(base, "music/stock.wav", "bm");

    write_text(arcade, level, "ln");
    write_text(arcade, "characters/4/model.bin", "wrong size");
    write_text(arcade, "mod.json",
               "{\"name\":\"Arcade Pack\",\"version\":\"1.1\",\"music\":{\"results\":\"results_custom.wav\"},"
               "\"models\":{\"weapons\":{\"7\":\"models/weapons/mapped_gun\"}}}");
    write_text(spare, "mod.json", "{\"name\":");

    snprintf(src, sizeof src, "%s/music/50.wav", sample);
    size_t wav_len = 0;
    uint8_t *wav = read_file_all(src, &wav_len);
    write_bytes(arcade, "music/menu.wav", wav, wav_len);
    write_bytes(arcade, "music/title.wav", wav, wav_len);
    write_bytes(arcade, "music/results_custom.wav", wav, wav_len);
    write_text(arcade, "music/53.wav", "not a valid wav file");

    write_glb(arcade, "models/weapons/3/model.glb", &PRISM_SPEC);
    write_text(arcade, "models/weapons/3/model.json",
               "{\"color\":[255,200,64,255],\"fit_bounds\":true,\"texture\":\"texture.png\"}");
    Buf png16 = {0};
    make_png(&png16, 16, 16, 255, 192, 48);
    write_bytes(arcade, "models/weapons/3/texture.png", png16.data, png16.len);
    free(png16.data);

    write_glb(arcade, "models/weapons/mapped_gun/model.glb", &PRISM_SPEC);
    write_text(arcade, "models/weapons/mapped_gun/model.json",
               "{\"scale\":10.0,\"color\":[80,220,255,255]}");

    write_glb(arcade, "models/characters/2/model.glb", &TWO_BONE_SPEC);
    write_text(arcade, "models/characters/2/model.json",
               "{\"color\":[64,255,128,255],\"double_sided\":true}");

    GlbSpec bad_index = {.pos = ONE_TRI, .vertices = 3, .primitives = 1, .index = {BAD_INDEX}, .index_count = {3},
                         .node_name = {"weapon"}};
    write_glb(arcade, "models/weapons/8/model.glb", &bad_index);
    GlbSpec far_vertex = {.pos = FAR_TRI, .vertices = 3, .primitives = 1, .index = {ONE_INDEX}, .index_count = {3},
                          .node_name = {"weapon"}};
    write_glb(arcade, "models/weapons/9/model.glb", &far_vertex);
    write_glb(arcade, "models/characters/10/model.glb", &TWO_BONE_SPEC);
    write_text(arcade, "models/characters/10/model.json", "{\"texture\":\"bad_tex.png\"}");
    Buf png13 = {0};
    make_png(&png13, 13, 13, 255, 0, 0);
    write_bytes(arcade, "models/characters/10/bad_tex.png", png13.data, png13.len);
    free(png13.data);
    GlbSpec empty = {.pos = ONE_TRI, .vertices = 3};
    write_glb(arcade, "models/characters/11/model.glb", &empty);
    GlbSpec moved = {.pos = ONE_TRI, .vertices = 3, .primitives = 1, .index = {ONE_INDEX}, .index_count = {3},
                     .node_name = {"weapon"}, .node_extra = "\"scale\":[2,2,2],"};
    write_glb(arcade, "models/weapons/12/model.glb", &moved);
    GlbSpec lines = {.pos = ONE_TRI, .vertices = 3, .primitives = 1, .index = {ONE_INDEX}, .index_count = {3},
                     .node_name = {"weapon"}, .mode = 1};
    write_glb(arcade, "models/weapons/13/model.glb", &lines);

    {
        ZipWriter z = {0};
        zip_add(&z, level, "1l", 2, true);
        zip_add(&z, character, "1c", 2, true);
        zip_add(&z, weapon, "1w", 2, true);
        zip_finish(&z);
        write_bytes(arcade, "10.pk3", z.out.data, z.out.len);
        free(z.out.data);
    }
    {
        ZipWriter z = {0};
        zip_add(&z, level, "2l", 2, true);
        zip_add(&z, character, "2c", 2, true);
        zip_add(&z, "music/50.wav", wav, wav_len, true);
        const char *extra[2] = {"Crosshairs/default.json", "Textures/Mint.png"};
        for (int i = 0; i < 2; ++i) {
            snprintf(src, sizeof src, "%s/%s", sample, extra[i]);
            size_t elen = 0;
            uint8_t *edata = read_file_all(src, &elen);
            zip_add(&z, extra[i], edata, elen, true);
            free(edata);
        }
        zip_finish(&z);
        write_bytes(arcade, "20.zip", z.out.data, z.out.len);
        free(z.out.data);
    }
    free(wav);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: make_fixtures fake-rom|vfs|mods ...\n");
        return 2;
    }
    if (strcmp(argv[1], "fake-rom") == 0) return cmd_fake_rom(argc - 2, argv + 2);
    if (strcmp(argv[1], "vfs") == 0) return cmd_vfs(argc - 2, argv + 2);
    if (strcmp(argv[1], "mods") == 0) return cmd_mods(argc - 2, argv + 2);
    fprintf(stderr, "make_fixtures: unknown command %s\n", argv[1]);
    return 2;
}
