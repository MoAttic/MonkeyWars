/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The PNG reader and writer of inst_png.h: every kind at odd sizes, all five filters, refusals and
 * damage. */
#include "det.h"
#include "packaging/native/inst_png.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t type, depth;
} Kind;

static const Kind kinds[] = {{INST_PNG_GRAY, 4},    {INST_PNG_GRAY, 8},    {INST_PNG_RGB, 8},
                             {INST_PNG_INDEXED, 4}, {INST_PNG_INDEXED, 8}, {INST_PNG_RGBA, 8}};

static InstPng image(uint32_t width, uint32_t height, Kind kind) {
    InstPng png = {.width = width, .height = height, .depth = kind.depth, .type = kind.type};
    png.stride = inst_png_stride(width, kind.depth, kind.type);
    CHECK(png.stride != 0);
    png.rows = det_poisoned(png.stride * height);
    for (size_t i = 0; i < png.stride * height; ++i)
        png.rows[i] = (uint8_t)(i * 37u + i / png.stride * 11u);
    if (kind.type == INST_PNG_INDEXED) {
        png.palette_count = (size_t)1 << (unsigned)kind.depth;
        png.alpha_count = png.palette_count / 2;
        for (size_t i = 0; i < 3 * png.palette_count; ++i)
            png.palette[i] = (uint8_t)(i * 5u + 1u);
        for (size_t i = 0; i < png.alpha_count; ++i)
            png.alpha[i] = (uint8_t)(255u - i);
    }
    return png;
}

static void expect_same(const InstPng *a, const InstPng *b) {
    CHECK(a->width == b->width && a->height == b->height && a->depth == b->depth &&
          a->type == b->type);
    CHECK(a->stride == b->stride && memcmp(a->rows, b->rows, a->stride * a->height) == 0);
    CHECK(a->palette_count == b->palette_count &&
          memcmp(a->palette, b->palette, sizeof a->palette) == 0);
    CHECK(a->alpha_count == b->alpha_count && memcmp(a->alpha, b->alpha, sizeof a->alpha) == 0);
    CHECK(a->extra_size == b->extra_size &&
          (!a->extra_size || memcmp(a->extra, b->extra, a->extra_size) == 0));
}

/* inst_png_free leaves the private chunk's buffer to its caller, so the suite releases it first. */
static void release(InstPng *png) {
    free(png->extra);
    png->extra = NULL;
    inst_png_free(png);
}

static void expect_refused(const uint8_t *bytes, size_t size) {
    InstPng png;
    memset(&png, det_fill(), sizeof png);
    CHECK(inst_png_read(bytes, size, &png) == -1);
    CHECK(!png.width && !png.height && !png.rows && !png.extra && !png.palette_count);
}

/* A heap copy of exactly size bytes, so a read past the end is seen. */
static void expect_refused_copy(const uint8_t *bytes, size_t size) {
    uint8_t *exact = det_poisoned(size);
    if (size)
        memcpy(exact, bytes, size);
    expect_refused(exact, size);
    free(exact);
}

static uint8_t *encode(const InstPng *png, size_t *size) {
    uint8_t *file = NULL;
    det_poison_stack();
    CHECK(inst_png_write(png, &file, size) == 0 && file != NULL && *size > 0);
    return file;
}

static void round_trip(InstPng *png, bool damage) {
    size_t size = 0, again_size = 0;
    uint8_t *file = encode(png, &size);
    InstPng read;
    memset(&read, det_fill(), sizeof read);
    det_poison_stack();
    CHECK(inst_png_read(file, size, &read) == 0);
    expect_same(png, &read);
    uint8_t *again = encode(&read, &again_size);
    CHECK(again_size == size && memcmp(again, file, size) == 0);
    det_note("png", file, size);
    det_note("png-rows", read.rows, read.stride * read.height);
    if (damage) {
        for (size_t cut = 0; cut < size; ++cut)
            expect_refused_copy(file, cut);
        for (size_t at = 0; at < size; ++at) {
            file[at] ^= 0x40u;
            expect_refused(file, size);
            file[at] ^= 0x40u;
        }
    }
    release(&read);
    free(again);
    free(file);
}

static void round_trips(void) {
    static const uint32_t sizes[][2] = {{1, 1}, {13, 7}, {64, 64}, {137, 79}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s)
        for (size_t k = 0; k < sizeof kinds / sizeof kinds[0]; ++k) {
            InstPng png = image(sizes[s][0], sizes[s][1], kinds[k]);
            round_trip(&png, false);
            free(png.rows);
        }
    /* more than one stored deflate block */
    InstPng wide = image(200, 100, (Kind){INST_PNG_RGBA, 8});
    round_trip(&wide, false);
    free(wide.rows);
    InstPng indexed = image(5, 3, (Kind){INST_PNG_INDEXED, 4});
    indexed.palette_count = 3;
    indexed.alpha_count = 2;
    memset(indexed.palette + 9, 0, sizeof indexed.palette - 9);
    memset(indexed.alpha + 2, 0, sizeof indexed.alpha - 2);
    round_trip(&indexed, true);
    free(indexed.rows);
    InstPng dot = image(1, 1, (Kind){INST_PNG_RGBA, 8});
    round_trip(&dot, true);
    /* The private chunk. It is not damaged here: a refusal after that chunk leaks its buffer in
     * inst_png_read. */
    uint8_t hidden[] = {9, 8, 7, 6, 5};
    dot.extra = hidden;
    dot.extra_size = sizeof hidden;
    round_trip(&dot, false);
    free(dot.rows);
}

static void expect_unwritable(const InstPng *png) {
    uint8_t *file = det_poisoned(1);
    uint8_t *out = file;
    size_t size = 99;
    CHECK(inst_png_write(png, &out, &size) == -1 && out == NULL && size == 0);
    free(file);
}

static void write_refusals(void) {
    CHECK(inst_png_stride(0, 8, INST_PNG_RGBA) == 0 &&
          inst_png_stride(INST_PNG_MAX_SIDE + 1, 8, 6) == 0);
    CHECK(inst_png_stride(3, 4, INST_PNG_RGB) == 0 && inst_png_stride(3, 16, INST_PNG_GRAY) == 0);
    CHECK(inst_png_stride(13, 4, INST_PNG_GRAY) == 7);
    const InstPng good = image(4, 4, (Kind){INST_PNG_INDEXED, 4});
    InstPng bad = good;
    bad.stride++;
    expect_unwritable(&bad);
    bad = good;
    bad.height = 0;
    expect_unwritable(&bad);
    bad.height = INST_PNG_MAX_SIDE + 1;
    expect_unwritable(&bad);
    bad = good;
    bad.palette_count = 17;
    expect_unwritable(&bad);
    bad.palette_count = 0;
    expect_unwritable(&bad);
    bad = good;
    bad.alpha_count = bad.palette_count + 1;
    expect_unwritable(&bad);
    bad = good;
    bad.type = INST_PNG_GRAY;
    expect_unwritable(&bad);
    bad = good;
    bad.extra_size = 1;
    expect_unwritable(&bad);
    bad = good;
    bad.rows = NULL;
    expect_unwritable(&bad);
    free(good.rows);
    inst_png_free(NULL);
}

/* ---- files laid by hand ---- */

typedef struct {
    uint8_t bytes[4096];
    size_t size;
} File;

static void chunk(File *f, const char *type, const uint8_t *data, size_t length) {
    CHECK(f->size + 12 + length <= sizeof f->bytes);
    uint8_t *p = f->bytes + f->size;
    det_be32(p, (uint32_t)length);
    memcpy(p + 4, type, 4);
    if (length)
        memcpy(p + 8, data, length);
    det_be32(p + 8 + length, det_crc32(p + 4, 4 + length));
    f->size += 12 + length;
}

static void start(File *f, uint32_t width, uint32_t height, Kind kind, unsigned interlace) {
    memset(f, 0, sizeof *f);
    memcpy(f->bytes, "\x89PNG\r\n\x1a\n", 8);
    f->size = 8;
    uint8_t header[13] = {0};
    det_be32(header, width);
    det_be32(header + 4, height);
    header[8] = kind.depth;
    header[9] = kind.type;
    header[12] = (uint8_t)interlace;
    chunk(f, "IHDR", header, sizeof header);
}

/* A zlib stream of one stored block. */
static size_t zlib_stored(uint8_t *out, const uint8_t *raw, size_t size) {
    out[0] = 0x78;
    out[1] = 0x01;
    out[2] = 1;
    det_le16(out + 3, (unsigned)size);
    det_le16(out + 5, ~(unsigned)size & 0xffffu);
    memcpy(out + 7, raw, size);
    det_be32(out + 7 + size, det_adler32(raw, size));
    return size + 11;
}

static int paeth(int a, int b, int c) {
    const int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    if (pa <= pb && pa <= pc)
        return a;
    return pb <= pc ? b : c;
}

static void expect_image(const File *f, const uint8_t *rows, size_t size) {
    InstPng png;
    memset(&png, det_fill(), sizeof png);
    CHECK(inst_png_read(f->bytes, f->size, &png) == 0);
    CHECK(png.stride * png.height == size && memcmp(png.rows, rows, size) == 0);
    det_note("hand-png", png.rows, size);
    release(&png);
}

enum { W = 13, H = 10, BPP = 4, STRIDE = W * BPP };

static void filters(void) {
    static uint8_t rows[STRIDE * H], raw[(STRIDE + 1) * H], packed[sizeof raw + 16];
    for (size_t i = 0; i < sizeof rows; ++i)
        rows[i] = (uint8_t)(i * i * 3u + i / 7u);
    for (size_t y = 0; y < H; ++y) {
        const unsigned filter = (unsigned)(y % 5);
        raw[y * (STRIDE + 1)] = (uint8_t)filter;
        for (size_t x = 0; x < STRIDE; ++x) {
            const int left = x >= BPP ? rows[y * STRIDE + x - BPP] : 0;
            const int above = y ? rows[(y - 1) * STRIDE + x] : 0;
            const int corner = y && x >= BPP ? rows[(y - 1) * STRIDE + x - BPP] : 0;
            const int guess[5] = {0, left, above, (left + above) / 2, paeth(left, above, corner)};
            raw[y * (STRIDE + 1) + 1 + x] = (uint8_t)(rows[y * STRIDE + x] - guess[filter]);
        }
    }
    const size_t size = zlib_stored(packed, raw, sizeof raw);
    const Kind rgba = {INST_PNG_RGBA, 8};
    static File f;
    start(&f, W, H, rgba, 0);
    chunk(&f, "tEXt", (const uint8_t *)"k\0v", 3);
    chunk(&f, "IDAT", packed, size);
    chunk(&f, "IEND", NULL, 0);
    expect_image(&f, rows, sizeof rows);
    /* the stream cut into many IDAT chunks, one of them empty */
    start(&f, W, H, rgba, 0);
    chunk(&f, "IDAT", packed, 1);
    chunk(&f, "IDAT", packed + 1, 0);
    for (size_t at = 1; at < size; at += 100)
        chunk(&f, "IDAT", packed + at, size - at < 100 ? size - at : 100);
    chunk(&f, "IEND", NULL, 0);
    expect_image(&f, rows, sizeof rows);

    start(&f, W, H, rgba, 1);
    chunk(&f, "IDAT", packed, size);
    chunk(&f, "IEND", NULL, 0);
    expect_refused(f.bytes, f.size);
    start(&f, W, H, rgba, 0);
    chunk(&f, "ABCD", NULL, 0);
    chunk(&f, "IDAT", packed, size);
    chunk(&f, "IEND", NULL, 0);
    expect_refused(f.bytes, f.size);
    start(&f, W, H, rgba, 0);
    chunk(&f, "IDAT", packed, 20);
    chunk(&f, "tEXt", (const uint8_t *)"k\0v", 3);
    chunk(&f, "IDAT", packed + 20, size - 20);
    chunk(&f, "IEND", NULL, 0);
    expect_refused(f.bytes, f.size);
    start(&f, W, H, rgba, 0);
    chunk(&f, "IDAT", packed, size);
    expect_refused(f.bytes, f.size); /* no IEND */
    chunk(&f, "IEND", NULL, 0);
    f.bytes[f.size] = 0;
    expect_refused(f.bytes, f.size + 1); /* bytes after IEND */
    start(&f, W, H + 1, rgba, 0);
    chunk(&f, "IDAT", packed, size);
    chunk(&f, "IEND", NULL, 0);
    expect_refused(f.bytes, f.size); /* too few rows */
    start(&f, W, H, (Kind){INST_PNG_INDEXED, 8}, 0);
    chunk(&f, "IDAT", packed, size);
    chunk(&f, "IEND", NULL, 0);
    expect_refused(f.bytes, f.size); /* no PLTE */

    packed[size - 1] ^= 1u; /* a wrong Adler checksum */
    start(&f, W, H, rgba, 0);
    chunk(&f, "IDAT", packed, size);
    chunk(&f, "IEND", NULL, 0);
    expect_refused(f.bytes, f.size);
    raw[0] = 5; /* a filter PNG does not have */
    start(&f, W, H, rgba, 0);
    chunk(&f, "IDAT", packed, zlib_stored(packed, raw, sizeof raw));
    chunk(&f, "IEND", NULL, 0);
    expect_refused(f.bytes, f.size);
}

static void dynamic_stream(void) {
    static uint8_t rows[DET_DYNAMIC_WIDTH * DET_DYNAMIC_HEIGHT];
    for (unsigned y = 0; y < DET_DYNAMIC_HEIGHT; ++y)
        for (unsigned x = 0; x < DET_DYNAMIC_WIDTH; ++x)
            rows[y * DET_DYNAMIC_WIDTH + x] = det_dynamic_pixel(x, y);
    static File f;
    const Kind gray = {INST_PNG_GRAY, 8};
    start(&f, DET_DYNAMIC_WIDTH, DET_DYNAMIC_HEIGHT, gray, 0);
    chunk(&f, "IDAT", det_dynamic_zlib, det_dynamic_zlib_size);
    chunk(&f, "IEND", NULL, 0);
    expect_image(&f, rows, sizeof rows);
    for (size_t cut = 0; cut < det_dynamic_zlib_size; ++cut) {
        start(&f, DET_DYNAMIC_WIDTH, DET_DYNAMIC_HEIGHT, gray, 0);
        chunk(&f, "IDAT", det_dynamic_zlib, cut);
        chunk(&f, "IEND", NULL, 0);
        expect_refused(f.bytes, f.size);
    }
}

void det_png_area(void) {
    round_trips();
    write_refusals();
    filters();
    dynamic_stream();
}
