/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_png.h"
#include "../../../tests/test_check.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Real zlib output of the 300 raw bytes sample() below: a fixed Huffman block and a dynamic Huffman block. */
static const uint8_t zlib_fixed[] = {
    0x78, 0x01, 0x63, 0x60, 0x60, 0x64, 0x64, 0x62, 0x50, 0x66, 0x64, 0xf8, 0xcf, 0xe4, 0xc6, 0x08, 0x64, 0x67, 0x32,
    0x30, 0x33, 0x32, 0xf4, 0x30, 0x31, 0x32, 0x32, 0x30, 0xac, 0x07, 0x4a, 0x30, 0x5f, 0x02, 0x4a, 0x30, 0x7e, 0x05,
    0x29, 0x92, 0x00, 0x4a, 0xfc, 0xb7, 0x06, 0x49, 0x30, 0xc6, 0x01, 0x25, 0x18, 0x1b, 0x81, 0x12, 0x8c, 0x4b, 0x40,
    0xba, 0x8f, 0x83, 0x74, 0xbf, 0x02, 0x49, 0x30, 0xf2, 0x82, 0xb4, 0x1b, 0x80, 0xb4, 0x07, 0x83, 0x74, 0x97, 0x81,
    0x74, 0xcf, 0x04, 0x49, 0x30, 0xed, 0x01, 0x69, 0xbf, 0x0f, 0x94, 0x60, 0x64, 0x02, 0xe9, 0x56, 0x05, 0xe9, 0x66,
    0xf0, 0x00, 0x69, 0xcf, 0x06, 0x69, 0xef, 0x03, 0x59, 0xbe, 0x11, 0xa4, 0xfb, 0x0a, 0xd8, 0xf2, 0xef, 0x20, 0xed,
    0x52, 0x20, 0xed, 0xb6, 0x20, 0xdd, 0x09, 0x20, 0xdd, 0xcd, 0x60, 0xcb, 0x97, 0x81, 0xb4, 0x9f, 0x04, 0x69, 0x7f,
    0x03, 0xd2, 0xcd, 0x0f, 0xd2, 0x6d, 0x04, 0xb6, 0x3c, 0x14, 0xa4, 0xbd, 0x02, 0xa4, 0x7d, 0x36, 0x48, 0xf7, 0x3e,
    0x90, 0xee, 0x87, 0x60, 0xcb, 0x59, 0x40, 0xda, 0xd5, 0x41, 0x96, 0x7b, 0x81, 0x74, 0xe7, 0x82, 0x2d, 0x9f, 0x00,
    0xd2, 0xbe, 0x19, 0xa4, 0xfd, 0x1a, 0xc8, 0xf2, 0x9f, 0x20, 0xdd, 0x32, 0x60, 0xcb, 0xed, 0x41, 0xda, 0x93, 0x40,
    0xda, 0x5b, 0x41, 0xba, 0x57, 0x80, 0x74, 0x9f, 0x66, 0x64, 0x04, 0x00, 0x32, 0x4e, 0x2f, 0xd2,
};
static const uint8_t zlib_dynamic[] = {
    0x78, 0xda, 0x1d, 0xcd, 0x31, 0x08, 0x81, 0x51, 0x14, 0x86, 0xe1, 0xf3, 0xdd, 0xdf, 0x2a, 0xab, 0x64, 0x93, 0xac,
    0xb2, 0x4a, 0x36, 0xc9, 0x2a, 0xab, 0x64, 0x93, 0xac, 0xb2, 0x4a, 0x36, 0xc9, 0x2a, 0xab, 0x64, 0x93, 0xac, 0xb2,
    0x4a, 0x36, 0xc9, 0x2a, 0xab, 0xac, 0x92, 0x89, 0xfb, 0xde, 0xed, 0xd4, 0x7b, 0x9e, 0x3e, 0x33, 0xc9, 0x59, 0x46,
    0xf6, 0x73, 0x15, 0xf9, 0xbb, 0x63, 0x91, 0x6c, 0xe2, 0x24, 0xb3, 0x8d, 0x0f, 0xd1, 0xc5, 0x07, 0xbd, 0x79, 0x4a,
    0xfa, 0xf0, 0x2b, 0x12, 0xd4, 0xf4, 0x41, 0x43, 0x1f, 0xb4, 0x44, 0x1f, 0xd1, 0x4f, 0x82, 0xe2, 0xf0, 0x3c, 0xbc,
    0x8e, 0xee, 0xa3, 0xe7, 0x04, 0xb7, 0x87, 0xdf, 0x7d, 0x90, 0x43, 0x67, 0xd1, 0x56, 0x85, 0x77, 0xe1, 0x53, 0xc6,
    0xb7, 0xe8, 0x6b, 0x18, 0xff, 0xc0, 0x53, 0xf0, 0x12, 0xba, 0x85, 0x1e, 0x85, 0xf1, 0x15, 0xfc, 0x04, 0x7f, 0xa1,
    0x13, 0xe8, 0x42, 0x18, 0x6f, 0xc0, 0x07, 0xf0, 0x05, 0xfa, 0x80, 0x7e, 0x84, 0xf1, 0x18, 0x3c, 0xc7, 0x78, 0x0d,
    0xdd, 0x0b, 0xe3, 0x33, 0xf8, 0x0e, 0x7e, 0x63, 0xfc, 0x8b, 0x4e, 0x87, 0xf1, 0x32, 0xbc, 0x0d, 0x1f, 0xa3, 0xd7,
    0xe8, 0xb3, 0xf4, 0x07, 0x32, 0x4e, 0x2f, 0xd2,
};

enum { SAMPLE_W = 24, SAMPLE_H = 12 };

/* The sample the vectors compress: rows of a filter byte 0 and SAMPLE_W gray samples. */
static uint8_t sample(unsigned i) {
    static const uint8_t cycle[12] = {0, 1, 1, 2, 0, 3, 1, 0, 255, 2, 1, 1};
    return i % 5 ? cycle[i % 12] : (uint8_t)(i * 7);
}

static void sample_raw(uint8_t *raw) {
    for (unsigned y = 0; y < SAMPLE_H; ++y) {
        raw[y * (SAMPLE_W + 1)] = 0;
        for (unsigned x = 0; x < SAMPLE_W; ++x)
            raw[y * (SAMPLE_W + 1) + 1 + x] = sample(y * SAMPLE_W + x);
    }
}

typedef struct {
    uint8_t bytes[1 << 20];
    size_t size;
} File;

static uint32_t crc32_bits(const uint8_t *p, size_t n, uint32_t crc) {
    crc = ~crc;
    for (size_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int bit = 0; bit < 8; ++bit)
            crc = crc >> 1 ^ (crc & 1 ? 0xedb88320u : 0);
    }
    return ~crc;
}

static uint32_t adler(const uint8_t *p, size_t n) {
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < n; ++i) {
        a = (a + p[i]) % 65521;
        b = (b + a) % 65521;
    }
    return b << 16 | a;
}

static void put32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static void start(File *f) {
    static const uint8_t signature[8] = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a};
    memcpy(f->bytes, signature, 8);
    f->size = 8;
}

/* A chunk with the right CRC. */
static void chunk(File *f, const char *type, const uint8_t *data, size_t n) {
    uint8_t *p = f->bytes + f->size;
    put32(p, (uint32_t)n);
    memcpy(p + 4, type, 4);
    if (data && n)
        memcpy(p + 8, data, n);
    put32(p + 8 + n, crc32_bits(p + 4, 4 + n, 0));
    f->size += 12 + n;
}

static void header(File *f, uint32_t w, uint32_t h, uint8_t depth, uint8_t type, uint8_t comp, uint8_t filter,
                   uint8_t interlace) {
    uint8_t body[13];
    put32(body, w);
    put32(body + 4, h);
    body[8] = depth;
    body[9] = type;
    body[10] = comp;
    body[11] = filter;
    body[12] = interlace;
    chunk(f, "IHDR", body, 13);
}

/* A zlib stream of uncompressed blocks, up to 65535 bytes each. */
static size_t zlib_stored(uint8_t *out, const uint8_t *raw, size_t n) {
    size_t q = 0;
    out[q++] = 0x78;
    out[q++] = 0x01;
    size_t at = 0;
    do {
        size_t part = n - at < 65535 ? n - at : 65535;
        out[q++] = at + part == n;
        out[q++] = (uint8_t)part;
        out[q++] = (uint8_t)(part >> 8);
        out[q++] = (uint8_t)~part;
        out[q++] = (uint8_t)(~part >> 8);
        memcpy(out + q, raw + at, part);
        q += part;
        at += part;
    } while (at < n);
    put32(out + q, adler(raw, n));
    return q + 4;
}

static uint8_t zbuf[1 << 20];

static void idat_stored(File *f, const uint8_t *raw, size_t n) {
    chunk(f, "IDAT", zbuf, zlib_stored(zbuf, raw, n));
}

static void finish(File *f) {
    chunk(f, "IEND", NULL, 0);
}

/* A gray 8 bit file of w by h from rows that already hold their filter bytes. */
static void gray_file(File *f, uint32_t w, uint32_t h, const uint8_t *raw) {
    start(f);
    header(f, w, h, 8, INST_PNG_GRAY, 0, 0, 0);
    idat_stored(f, raw, (w + 1) * h);
    finish(f);
}

static InstPng png;
static File file;

static int read_file(void) {
    inst_png_free(&png);
    return inst_png_read(file.bytes, file.size, &png);
}

static void refused(const char *what) {
    Test_Check(read_file() == -1 && !png.rows && !png.width, what);
}

static void accepted(const char *what) {
    Test_Check(read_file() == 0 && png.rows, what);
}

/* Deflate bits, least significant first. */
typedef struct {
    uint8_t bytes[4096];
    size_t size;
    unsigned accumulator, count;
} Bits;

static void put_bits(Bits *w, unsigned value, unsigned n) {
    for (unsigned i = 0; i < n; ++i) {
        w->accumulator |= ((value >> i) & 1u) << w->count;
        if (++w->count == 8) {
            w->bytes[w->size++] = (uint8_t)w->accumulator;
            w->accumulator = w->count = 0;
        }
    }
}

/* A Huffman code, its most significant bit first. */
static void put_code(Bits *w, unsigned code, unsigned n) {
    while (n--)
        put_bits(w, code >> n & 1u, 1);
}

static void flush_bits(Bits *w) {
    if (w->count) {
        w->bytes[w->size++] = (uint8_t)w->accumulator;
        w->accumulator = w->count = 0;
    }
}

static void fixed_symbol(Bits *w, unsigned symbol) {
    if (symbol < 144)
        put_code(w, 0x30 + symbol, 8);
    else if (symbol < 256)
        put_code(w, 0x190 + symbol - 144, 9);
    else if (symbol < 280)
        put_code(w, symbol - 256, 7);
    else
        put_code(w, 0xc0 + symbol - 280, 8);
}

/* The canonical code of a symbol, 0 length when it has none. */
static unsigned canonical(const uint8_t *length, unsigned n, unsigned symbol, unsigned *code) {
    unsigned count[16] = {0}, next[16] = {0}, c = 0;
    for (unsigned i = 0; i < n; ++i)
        count[length[i]]++;
    count[0] = 0;
    for (unsigned len = 1; len < 16; ++len) {
        c = (c + count[len - 1]) << 1;
        next[len] = c;
    }
    for (unsigned i = 0; i < symbol; ++i)
        if (length[i])
            next[length[i]]++;
    *code = next[length[symbol]];
    return length[symbol];
}

static void emit(Bits *w, const uint8_t *length, unsigned n, unsigned symbol) {
    unsigned code, bits = canonical(length, n, symbol, &code);
    put_code(w, code, bits);
}

/* A dynamic block header whose code lengths are sent as four bit codes, then nothing else. */
static void dynamic_header(Bits *w, unsigned final, const uint8_t *lit, unsigned nlen, const uint8_t *dist, unsigned ndist) {
    put_bits(w, final, 1);
    put_bits(w, 2, 2);
    put_bits(w, nlen - 257, 5);
    put_bits(w, ndist - 1, 5);
    put_bits(w, 15, 4);
    for (unsigned i = 0; i < 19; ++i)
        put_bits(w, i < 3 ? 0 : 4, 3); /* 16, 17 and 18 unused, the other sixteen symbols four bits each */
    for (unsigned i = 0; i < nlen + ndist; ++i)
        put_code(w, i < nlen ? lit[i] : dist[i - nlen], 4);
}

/* A zlib stream around deflate bytes for raw data. */
static size_t zlib_around(uint8_t *out, const Bits *w, const uint8_t *raw, size_t n) {
    out[0] = 0x78;
    out[1] = 0x01;
    memcpy(out + 2, w->bytes, w->size);
    put32(out + 2 + w->size, adler(raw, n));
    return 6 + w->size;
}

/* A 4 by 1 gray file whose zlib stream is the given deflate bytes, expecting the raw bytes. */
static void deflate_file(const Bits *w) {
    static const uint8_t raw[5] = {0, 200, 3, 4, 5};
    start(&file);
    header(&file, 4, 1, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "IDAT", zbuf, zlib_around(zbuf, w, raw, sizeof raw));
    finish(&file);
}

static void strides(void) {
    Test_Check(inst_png_stride(1, 8, INST_PNG_GRAY) == 1 && inst_png_stride(3, 4, INST_PNG_GRAY) == 2 &&
                   inst_png_stride(4, 4, INST_PNG_GRAY) == 2 && inst_png_stride(5, 8, INST_PNG_INDEXED) == 5 &&
                   inst_png_stride(5, 4, INST_PNG_INDEXED) == 3 && inst_png_stride(5, 8, INST_PNG_RGB) == 15 &&
                   inst_png_stride(5, 8, INST_PNG_RGBA) == 20 && inst_png_stride(INST_PNG_MAX_SIDE, 8, INST_PNG_RGBA) == 16384,
               "the rows of every supported kind");
    Test_Check(!inst_png_stride(0, 8, INST_PNG_GRAY) && !inst_png_stride(INST_PNG_MAX_SIDE + 1, 8, INST_PNG_GRAY) &&
                   !inst_png_stride(4, 16, INST_PNG_GRAY) && !inst_png_stride(4, 2, INST_PNG_GRAY) &&
                   !inst_png_stride(4, 4, INST_PNG_RGB) && !inst_png_stride(4, 4, INST_PNG_RGBA) &&
                   !inst_png_stride(4, 8, 4) && !inst_png_stride(4, 8, 5) && !inst_png_stride(4, 1, INST_PNG_INDEXED),
               "everything else has no rows");
}

static void fill(uint8_t *p, size_t n, unsigned seed) {
    for (size_t i = 0; i < n; ++i) {
        seed = seed * 1664525u + 1013904223u;
        p[i] = (uint8_t)(seed >> 24);
    }
}

/* The image of a kind with pseudo random rows, its palette and alpha when it has them. */
static InstPng make(uint32_t w, uint32_t h, uint8_t depth, uint8_t type, size_t colors, size_t alpha) {
    InstPng image = {.width = w, .height = h, .depth = depth, .type = type, .stride = inst_png_stride(w, depth, type)};
    image.rows = malloc(image.stride * h);
    Test_Check(image.rows != NULL, "the rows of an image");
    fill(image.rows, image.stride * h, w * 31 + h);
    if (type == INST_PNG_INDEXED) {
        image.palette_count = colors;
        image.alpha_count = alpha;
        fill(image.palette, 3 * colors, 7);
        fill(image.alpha, alpha, 9);
    }
    return image;
}

static void round_trip(InstPng image, const char *what) {
    uint8_t *bytes;
    size_t size;
    Test_Check(inst_png_write(&image, &bytes, &size) == 0 && bytes && size > 8, what);
    InstPng back;
    Test_Check(inst_png_read(bytes, size, &back) == 0, what);
    Test_Check(back.width == image.width && back.height == image.height && back.depth == image.depth &&
                   back.type == image.type && back.stride == image.stride &&
                   !memcmp(back.rows, image.rows, image.stride * image.height) &&
                   back.palette_count == image.palette_count && !memcmp(back.palette, image.palette, 3 * image.palette_count) &&
                   back.alpha_count == image.alpha_count && !memcmp(back.alpha, image.alpha, image.alpha_count) &&
                   back.extra_size == image.extra_size && (!image.extra_size || !memcmp(back.extra, image.extra, image.extra_size)),
               what);
    inst_png_free(&back);
    free(bytes);
    free(image.rows);
    free(image.extra);
}

static void round_trips(void) {
    round_trip(make(1, 1, 8, INST_PNG_GRAY, 0, 0), "a one pixel gray image");
    round_trip(make(7, 5, 4, INST_PNG_GRAY, 0, 0), "a gray 4 bit image of odd width");
    round_trip(make(9, 9, 8, INST_PNG_GRAY, 0, 0), "a gray 8 bit image");
    round_trip(make(6, 3, 8, INST_PNG_RGB, 0, 0), "an RGB image");
    round_trip(make(5, 4, 8, INST_PNG_RGBA, 0, 0), "an RGBA image");
    round_trip(make(5, 4, 4, INST_PNG_INDEXED, 16, 16), "a 4 bit indexed image with a full palette and alpha");
    round_trip(make(5, 4, 4, INST_PNG_INDEXED, 3, 0), "a 4 bit indexed image with a short palette and no alpha");
    round_trip(make(5, 4, 8, INST_PNG_INDEXED, 256, 100), "an 8 bit indexed image with part of the alpha");
    /* 300 by 300 RGBA is 360300 raw bytes: six uncompressed blocks */
    round_trip(make(300, 300, 8, INST_PNG_RGBA, 0, 0), "an image that needs several uncompressed blocks");
    round_trip(make(INST_PNG_MAX_SIDE, 1, 8, INST_PNG_GRAY, 0, 0), "an image as wide as the most");
    InstPng padded = make(5, 3, 8, INST_PNG_INDEXED, 7, 7);
    padded.extra_size = 40;
    padded.extra = malloc(40);
    Test_Check(padded.extra != NULL, "a private chunk");
    fill(padded.extra, 40, 3);
    round_trip(padded, "an indexed image with the private padding chunk");
    InstPng plain = make(5, 3, 8, INST_PNG_GRAY, 0, 0);
    plain.extra_size = 1;
    plain.extra = malloc(1);
    Test_Check(plain.extra != NULL, "a private chunk of one byte");
    plain.extra[0] = 0;
    round_trip(plain, "a gray image with one byte of padding");
}

static void write_refusals(void) {
    uint8_t *bytes = NULL;
    size_t size = 1;
    InstPng ok = make(4, 2, 8, INST_PNG_GRAY, 0, 0), bad;
    bad = ok;
    bad.stride += 1;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1 && !bytes && !size, "a stride that is not the rows' is refused");
    bad = ok;
    bad.depth = 16;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "a depth that has no rows is refused");
    bad = ok;
    bad.height = 0;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "no rows is refused");
    bad = ok;
    bad.height = INST_PNG_MAX_SIDE + 1;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "too many rows is refused");
    bad = ok;
    bad.rows = NULL;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "no pixels is refused");
    bad = ok;
    bad.palette_count = 2;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "a palette on a gray image is refused");
    bad = ok;
    bad.alpha_count = 1;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "alpha on a gray image is refused");
    bad = ok;
    bad.extra_size = 3;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "padding bytes that are not there are refused");
    bad = ok;
    bad.extra = ok.rows;
    bad.extra_size = INST_PNG_MAX_EXTRA + 1;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "more padding than the most is refused");
    free(ok.rows);

    InstPng indexed = make(4, 2, 4, INST_PNG_INDEXED, 4, 2);
    bad = indexed;
    bad.palette_count = 0;
    bad.alpha_count = 0;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "an indexed image with no palette is refused");
    bad = indexed;
    bad.palette_count = 17;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "a palette past the depth is refused");
    bad = indexed;
    bad.alpha_count = 5;
    Test_Check(inst_png_write(&bad, &bytes, &size) == -1, "more alpha than colours is refused");
    free(indexed.rows);
}

static void signature_and_chunks(void) {
    uint8_t rows[2 * 3] = {0, 10, 20, 0, 30, 40};
    gray_file(&file, 2, 2, rows);
    accepted("a plain gray image reads");
    Test_Check(png.width == 2 && png.height == 2 && png.rows[0] == 10 && png.rows[3] == 40, "with its pixels");

    gray_file(&file, 2, 2, rows);
    file.bytes[1] = 'X';
    refused("a bad signature is refused");
    file.size = 7;
    refused("a file shorter than the signature is refused");
    gray_file(&file, 2, 2, rows);
    file.size = 8;
    refused("a file of the signature alone is refused");
    gray_file(&file, 2, 2, rows);
    file.size = 8 + 5;
    refused("a truncated chunk header is refused");
    gray_file(&file, 2, 2, rows);
    file.size -= 3;
    refused("a truncated file is refused");
    gray_file(&file, 2, 2, rows);
    put32(file.bytes + 8, 0x7fffffffu);
    refused("a chunk longer than the file is refused");
    gray_file(&file, 2, 2, rows);
    file.bytes[8 + 8] ^= 1; /* a byte of IHDR's body */
    refused("a chunk with a wrong CRC is refused");

    start(&file);
    chunk(&file, "IDAT", NULL, 0);
    refused("a file that does not start with IHDR is refused");
    start(&file);
    chunk(&file, "IHDR", (const uint8_t *)"\0\0\0\2\0\0\0\2\10\0\0\0", 12);
    refused("an IHDR of the wrong length is refused");

    static const struct {
        uint32_t w, h;
        uint8_t depth, type, comp, filter, interlace;
        const char *what;
    } headers[] = {
        {0, 2, 8, 0, 0, 0, 0, "a width of 0"},
        {INST_PNG_MAX_SIDE + 1, 2, 8, 0, 0, 0, 0, "a width past the most"},
        {2, 0, 8, 0, 0, 0, 0, "a height of 0"},
        {2, INST_PNG_MAX_SIDE + 1, 8, 0, 0, 0, 0, "a height past the most"},
        {2, 2, 16, 0, 0, 0, 0, "a depth of 16"},
        {2, 2, 8, 4, 0, 0, 0, "gray with alpha"},
        {2, 2, 8, 0, 1, 0, 0, "a compression method"},
        {2, 2, 8, 0, 0, 1, 0, "a filter method"},
        {2, 2, 8, 0, 0, 0, 1, "interlacing"},
    };
    for (size_t i = 0; i < sizeof headers / sizeof *headers; ++i) {
        start(&file);
        header(&file, headers[i].w, headers[i].h, headers[i].depth, headers[i].type, headers[i].comp, headers[i].filter,
               headers[i].interlace);
        idat_stored(&file, rows, 6);
        finish(&file);
        refused(headers[i].what);
    }

    /* the order and the rest of the chunks */
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    finish(&file);
    refused("a file with no image data is refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    idat_stored(&file, rows, 6);
    refused("a file with no IEND is refused");
    gray_file(&file, 2, 2, rows);
    file.bytes[file.size++] = 0;
    refused("bytes after IEND are refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    idat_stored(&file, rows, 6);
    chunk(&file, "IEND", rows, 1);
    refused("an IEND with a body is refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "abCD", rows, 3);
    idat_stored(&file, rows, 6);
    chunk(&file, "zzZZ", rows, 3);
    finish(&file);
    accepted("ancillary chunks are skipped");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "ABCD", rows, 3);
    idat_stored(&file, rows, 6);
    finish(&file);
    refused("a critical chunk that is not known is refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "rwPd", rows, 3);
    idat_stored(&file, rows, 6);
    finish(&file);
    accepted("the private padding chunk reads");
    Test_Check(png.extra_size == 3 && png.extra[2] == 20, "with its bytes");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "rwPd", rows, 3);
    chunk(&file, "rwPd", rows, 3);
    idat_stored(&file, rows, 6);
    finish(&file);
    refused("two padding chunks are refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "rwPd", NULL, 0);
    idat_stored(&file, rows, 6);
    finish(&file);
    refused("an empty padding chunk is refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    idat_stored(&file, rows, 6);
    chunk(&file, "rwPd", rows, 3);
    finish(&file);
    refused("a padding chunk after the image data is refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "IDAT", zbuf, zlib_stored(zbuf, rows, 6));
    chunk(&file, "abCD", rows, 1);
    chunk(&file, "IDAT", zbuf, 0);
    finish(&file);
    refused("image data in two runs is refused");
    /* the data may be split across IDAT chunks that follow each other */
    size_t z = zlib_stored(zbuf, rows, 6);
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "IDAT", zbuf, 5);
    chunk(&file, "IDAT", zbuf + 5, z - 5);
    finish(&file);
    accepted("image data in two IDAT chunks reads");
    Test_Check(png.rows[3] == 40, "joined");
}

static void palette_chunks(void) {
    uint8_t rows[2 * 3] = {0, 1, 0, 0, 0, 1};
    uint8_t colors[6] = {1, 2, 3, 4, 5, 6};
    uint8_t alpha[2] = {7, 8};
    static const struct {
        int palette, alpha, palette_again, alpha_after_data, palette_after_data, length;
        uint8_t type, depth;
        const char *what;
    } cases[] = {
        {1, 1, 0, 0, 0, 6, INST_PNG_INDEXED, 8, "a palette with alpha reads"},
        {1, 0, 0, 0, 0, 6, INST_PNG_INDEXED, 8, "a palette without alpha reads"},
        {0, 0, 0, 0, 0, 6, INST_PNG_INDEXED, 8, "an indexed image with no palette is refused"},
        {1, 0, 1, 0, 0, 6, INST_PNG_INDEXED, 8, "two palettes are refused"},
        {1, 0, 0, 0, 0, 0, INST_PNG_INDEXED, 8, "an empty palette is refused"},
        {1, 0, 0, 0, 0, 5, INST_PNG_INDEXED, 8, "a palette that is not whole colours is refused"},
        {1, 1, 0, 0, 0, 6, INST_PNG_GRAY, 8, "a palette in a gray image is refused"},
        {0, 1, 0, 0, 0, 6, INST_PNG_INDEXED, 8, "alpha before the palette is refused"},
        {1, 1, 0, 1, 0, 6, INST_PNG_INDEXED, 8, "alpha twice is refused"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        start(&file);
        header(&file, 2, 2, cases[i].depth, cases[i].type, 0, 0, 0);
        if (cases[i].alpha && !cases[i].palette)
            chunk(&file, "tRNS", alpha, 2);
        if (cases[i].palette)
            chunk(&file, "PLTE", colors, (size_t)cases[i].length);
        if (cases[i].palette_again)
            chunk(&file, "PLTE", colors, 6);
        if (cases[i].alpha)
            chunk(&file, "tRNS", alpha, 2);
        if (cases[i].alpha_after_data)
            chunk(&file, "tRNS", alpha, 2);
        idat_stored(&file, rows, 6);
        finish(&file);
        if (i < 2)
            accepted(cases[i].what);
        else
            refused(cases[i].what);
    }
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_INDEXED, 0, 0, 0);
    chunk(&file, "PLTE", colors, 6);
    chunk(&file, "tRNS", alpha, 2);
    idat_stored(&file, rows, 6);
    finish(&file);
    accepted("the palette and alpha are kept");
    Test_Check(png.palette_count == 2 && png.palette[5] == 6 && png.alpha_count == 2 && png.alpha[1] == 8, "as given");

    uint8_t long_alpha[3] = {1, 2, 3};
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_INDEXED, 0, 0, 0);
    chunk(&file, "PLTE", colors, 6);
    chunk(&file, "tRNS", long_alpha, 3);
    idat_stored(&file, rows, 6);
    finish(&file);
    refused("more alpha than colours is refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_INDEXED, 0, 0, 0);
    chunk(&file, "PLTE", colors, 6);
    chunk(&file, "tRNS", NULL, 0);
    idat_stored(&file, rows, 6);
    finish(&file);
    refused("empty alpha is refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_RGB, 0, 0, 0);
    chunk(&file, "tRNS", alpha, 2);
    idat_stored(&file, rows, 6);
    finish(&file);
    refused("alpha in an RGB image is refused");
    start(&file);
    header(&file, 2, 2, 4, INST_PNG_INDEXED, 0, 0, 0);
    uint8_t seventeen[51] = {0};
    chunk(&file, "PLTE", seventeen, 51);
    idat_stored(&file, rows, 4);
    finish(&file);
    refused("17 colours at 4 bits are refused");
    start(&file);
    header(&file, 2, 2, 8, INST_PNG_INDEXED, 0, 0, 0);
    idat_stored(&file, rows, 6);
    chunk(&file, "PLTE", colors, 6);
    finish(&file);
    refused("a palette after the data is refused");
}

static void zlib_vectors(void) {
    uint8_t raw[SAMPLE_H * (SAMPLE_W + 1)];
    sample_raw(raw);
    const uint8_t *vectors[2] = {zlib_fixed, zlib_dynamic};
    const size_t sizes[2] = {sizeof zlib_fixed, sizeof zlib_dynamic};
    for (int v = 0; v < 2; ++v) {
        start(&file);
        header(&file, SAMPLE_W, SAMPLE_H, 8, INST_PNG_GRAY, 0, 0, 0);
        chunk(&file, "IDAT", vectors[v], sizes[v]);
        finish(&file);
        accepted(v ? "a dynamic Huffman image reads" : "a fixed Huffman image reads");
        int same = 1;
        for (unsigned y = 0; y < SAMPLE_H; ++y)
            same &= !memcmp(png.rows + y * SAMPLE_W, raw + y * (SAMPLE_W + 1) + 1, SAMPLE_W);
        Test_Check(same, v ? "with the dynamic image's pixels" : "with the fixed image's pixels");
        /* the stream cut short, with a wrong checksum and with bytes to spare */
        for (size_t cut = 1; cut <= 12; ++cut) {
            start(&file);
            header(&file, SAMPLE_W, SAMPLE_H, 8, INST_PNG_GRAY, 0, 0, 0);
            chunk(&file, "IDAT", vectors[v], sizes[v] - cut);
            finish(&file);
            refused("a stream that is cut short is refused");
        }
        uint8_t damaged[512];
        memcpy(damaged, vectors[v], sizes[v]);
        damaged[sizes[v] - 1] ^= 1;
        start(&file);
        header(&file, SAMPLE_W, SAMPLE_H, 8, INST_PNG_GRAY, 0, 0, 0);
        chunk(&file, "IDAT", damaged, sizes[v]);
        finish(&file);
        refused("a wrong checksum is refused");
        memcpy(damaged, vectors[v], sizes[v]);
        damaged[sizes[v]] = 0;
        start(&file);
        header(&file, SAMPLE_W, SAMPLE_H, 8, INST_PNG_GRAY, 0, 0, 0);
        chunk(&file, "IDAT", damaged, sizes[v] + 1);
        finish(&file);
        refused("a stream with bytes to spare is refused");
        /* the image one row taller than the stream holds */
        start(&file);
        header(&file, SAMPLE_W, SAMPLE_H + 1, 8, INST_PNG_GRAY, 0, 0, 0);
        chunk(&file, "IDAT", vectors[v], sizes[v]);
        finish(&file);
        refused("a stream that fills too few bytes is refused");
        start(&file);
        header(&file, SAMPLE_W, SAMPLE_H - 1, 8, INST_PNG_GRAY, 0, 0, 0);
        chunk(&file, "IDAT", vectors[v], sizes[v]);
        finish(&file);
        refused("a stream that fills too many bytes is refused");
        /* Every single bit of the stream flipped is refused, or read as bytes the stream's Adler-32 still vouches for.
         * Adler-32 is weak on short data: a few flips decode to other bytes with the same sum, and zlib itself accepts
         * them, so the checksum is the most a reader can promise. */
        for (size_t bit = 16; bit < (sizes[v] - 5) * 8; ++bit) {
            memcpy(damaged, vectors[v], sizes[v]);
            damaged[bit / 8] ^= (uint8_t)(1u << (bit % 8));
            start(&file);
            header(&file, SAMPLE_W, SAMPLE_H, 8, INST_PNG_GRAY, 0, 0, 0);
            chunk(&file, "IDAT", damaged, sizes[v]);
            finish(&file);
            int vouched = 1;
            if (read_file() == 0) {
                uint8_t again[sizeof raw];
                for (unsigned y = 0; y < SAMPLE_H; ++y) {
                    again[y * (SAMPLE_W + 1)] = 0;
                    memcpy(again + y * (SAMPLE_W + 1) + 1, png.rows + y * SAMPLE_W, SAMPLE_W);
                }
                vouched = adler(again, sizeof again) == adler(raw, sizeof raw);
            }
            char what[192];
            snprintf(what, sizeof what, "a flipped bit gives a refusal or bytes of the same checksum (vector %d, bit %zu)", v,
                     bit);
            Test_Check(vouched, what);
        }
    }
}

static void zlib_headers(void) {
    static const uint8_t raw[5] = {0, 1, 2, 3, 4};
    uint8_t z[64];
    size_t n = zlib_stored(z, raw, 5);
    static const struct {
        uint8_t first, second;
        const char *what;
    } heads[] = {
        {0x79, 0x01, "a compression method other than deflate"}, /* CM 9 */
        {0x88, 0x1c, "a window past 32 KiB"},
        {0x78, 0x02, "a header whose check bits fail"},
        {0x78, 0x20, "a preset dictionary"},
    };
    for (size_t i = 0; i < sizeof heads / sizeof *heads; ++i) {
        z[0] = heads[i].first;
        z[1] = heads[i].second;
        start(&file);
        header(&file, 4, 1, 8, INST_PNG_GRAY, 0, 0, 0);
        chunk(&file, "IDAT", z, n);
        finish(&file);
        refused(heads[i].what);
    }
    start(&file);
    header(&file, 4, 1, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "IDAT", z, 5);
    finish(&file);
    refused("a stream shorter than its header and checksum is refused");
}

static void stored_blocks(void) {
    static const uint8_t raw[5] = {0, 200, 3, 4, 5};
    Bits w = {0};
    /* a stored block, then the same block with each fault */
    for (int fault = 0; fault < 4; ++fault) {
        w = (Bits){0};
        put_bits(&w, 1, 1);
        put_bits(&w, 0, 2);
        flush_bits(&w);
        unsigned len = fault == 3 ? 6 : 5;
        w.bytes[w.size++] = (uint8_t)len;
        w.bytes[w.size++] = 0;
        w.bytes[w.size++] = fault == 1 ? 0 : (uint8_t)~len;
        w.bytes[w.size++] = 0xff;
        for (unsigned i = 0; i < (fault == 2 ? 3 : 5); ++i)
            w.bytes[w.size++] = raw[i];
        deflate_file(&w);
        if (!fault) {
            accepted("a stored block reads");
            Test_Check(png.rows[0] == 200 && png.rows[3] == 5, "with its bytes");
        } else {
            refused(fault == 1 ? "a stored block whose length check fails is refused"
                    : fault == 2 ? "a stored block longer than the stream is refused"
                                 : "a stored block longer than the image is refused");
        }
    }
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 0, 2);
    flush_bits(&w);
    w.bytes[w.size++] = 5;
    deflate_file(&w);
    refused("a stored block with no length is refused");
}

static void fixed_blocks(void) {
    static const uint8_t raw[5] = {0, 200, 3, 4, 5};
    Bits w = {0};
    put_bits(&w, 1, 1);
    put_bits(&w, 1, 2);
    for (unsigned i = 0; i < 5; ++i)
        fixed_symbol(&w, raw[i]);
    fixed_symbol(&w, 256);
    flush_bits(&w);
    deflate_file(&w);
    accepted("literals in a fixed block read");
    Test_Check(png.rows[0] == 200, "with a literal over 143");

    /* a match of three bytes at distance one: the raw 0, 0, 0, 0, 0 */
    static const uint8_t zeros[5] = {0, 0, 0, 0, 0};
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 1, 2);
    fixed_symbol(&w, 0);
    fixed_symbol(&w, 257); /* length 3 */
    put_code(&w, 0, 5);    /* distance 1 */
    fixed_symbol(&w, 0);
    fixed_symbol(&w, 256);
    flush_bits(&w);
    {
        start(&file);
        header(&file, 4, 1, 8, INST_PNG_GRAY, 0, 0, 0);
        chunk(&file, "IDAT", zbuf, zlib_around(zbuf, &w, zeros, sizeof zeros));
        finish(&file);
        accepted("a match in a fixed block reads");
    }

    struct {
        const char *what;
        unsigned literals;
        int symbol, distance_code;
        unsigned extra_bits, extra;
    } cases[] = {
        {"a match further back than the output is refused", 1, 257, 1, 0, 0},
        {"a match longer than the image is refused", 1, 285, 0, 0, 0},
        {"a length symbol past 285 is refused", 1, 286, 0, 0, 0},
        {"a distance symbol past 29 is refused", 1, 257, 30, 0, 0},
        {"more literals than the image holds is refused", 6, -1, 0, 0, 0},
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        w = (Bits){0};
        put_bits(&w, 1, 1);
        put_bits(&w, 1, 2);
        for (unsigned k = 0; k < cases[i].literals; ++k)
            fixed_symbol(&w, 0);
        if (cases[i].symbol >= 0) {
            fixed_symbol(&w, (unsigned)cases[i].symbol);
            put_code(&w, (unsigned)cases[i].distance_code, 5);
        }
        fixed_symbol(&w, 256);
        flush_bits(&w);
        deflate_file(&w);
        refused(cases[i].what);
    }
    /* a length with extra bits and a distance with extra bits */
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 1, 2);
    for (unsigned i = 0; i < 3; ++i)
        fixed_symbol(&w, 0);
    fixed_symbol(&w, 265); /* length 11 or 12: one extra bit */
    put_bits(&w, 0, 1);
    put_code(&w, 4, 5); /* distance 5 or 6: one extra bit, but only 3 bytes are behind us */
    put_bits(&w, 0, 1);
    fixed_symbol(&w, 256);
    flush_bits(&w);
    deflate_file(&w);
    refused("extra bits are read and the match is checked against them");
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 1, 2);
    fixed_symbol(&w, 0);
    fixed_symbol(&w, 265);
    flush_bits(&w);
    deflate_file(&w);
    refused("a stream that ends in a length's extra bits is refused");
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 1, 2);
    fixed_symbol(&w, 0);
    fixed_symbol(&w, 257);
    put_code(&w, 4, 5);
    flush_bits(&w);
    deflate_file(&w);
    refused("a stream that ends in a distance's extra bits is refused");
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 3, 2);
    flush_bits(&w);
    deflate_file(&w);
    refused("a block of type 3 is refused");
    w = (Bits){0};
    put_bits(&w, 1, 1);
    flush_bits(&w);
    deflate_file(&w);
    refused("a block with no type is refused");
    w = (Bits){0};
    flush_bits(&w);
    deflate_file(&w);
    refused("a stream with no block is refused");
    w = (Bits){0};
    put_bits(&w, 0, 1);
    put_bits(&w, 1, 2);
    for (unsigned i = 0; i < 5; ++i)
        fixed_symbol(&w, raw[i]);
    fixed_symbol(&w, 256);
    flush_bits(&w);
    deflate_file(&w);
    refused("a stream that never ends its last block is refused");
    w = (Bits){0};
    put_bits(&w, 0, 1);
    put_bits(&w, 1, 2);
    for (unsigned i = 0; i < 2; ++i)
        fixed_symbol(&w, raw[i]);
    fixed_symbol(&w, 256);
    put_bits(&w, 1, 1);
    put_bits(&w, 1, 2);
    for (unsigned i = 2; i < 5; ++i)
        fixed_symbol(&w, raw[i]);
    fixed_symbol(&w, 256);
    flush_bits(&w);
    deflate_file(&w);
    accepted("two blocks read");
}

static void dynamic_blocks(void) {
    static const uint8_t raw[5] = {0, 0, 0, 0, 0};
    uint8_t lit[257] = {0}, dist[1] = {0};
    Bits w;
    /* literal 0 and the end of the block, one bit each, and no distances */
    lit[0] = 1;
    lit[256] = 1;
    w = (Bits){0};
    dynamic_header(&w, 1, lit, 257, dist, 1);
    for (unsigned i = 0; i < 5; ++i)
        emit(&w, lit, 257, 0);
    emit(&w, lit, 257, 256);
    flush_bits(&w);
    {
        start(&file);
        header(&file, 4, 1, 8, INST_PNG_GRAY, 0, 0, 0);
        chunk(&file, "IDAT", zbuf, zlib_around(zbuf, &w, raw, sizeof raw));
        finish(&file);
        accepted("a handmade dynamic block reads");
    }
    /* a match through a distance code that is a single code: allowed to be incomplete */
    lit[1] = 0;
    uint8_t lit_match[258] = {0};
    lit_match[0] = 1;
    lit_match[256] = 2;
    lit_match[257] = 2;
    dist[0] = 1;
    w = (Bits){0};
    dynamic_header(&w, 1, lit_match, 258, dist, 1);
    emit(&w, lit_match, 258, 0);
    emit(&w, lit_match, 258, 257); /* three more zeros at distance one */
    put_code(&w, 0, 1);
    emit(&w, lit_match, 258, 0);
    emit(&w, lit_match, 258, 256);
    flush_bits(&w);
    {
        start(&file);
        header(&file, 4, 1, 8, INST_PNG_GRAY, 0, 0, 0);
        chunk(&file, "IDAT", zbuf, zlib_around(zbuf, &w, raw, sizeof raw));
        finish(&file);
        accepted("a single distance code may be incomplete");
    }

    struct {
        const char *what;
        uint8_t lit[257];
        uint8_t dist[2];
        unsigned ndist;
    } bad[4];
    memset(bad, 0, sizeof bad);
    /* an over subscribed literal code: three symbols of one bit */
    bad[0].what = "an over subscribed literal code is refused";
    bad[0].lit[0] = bad[0].lit[1] = bad[0].lit[256] = 1;
    bad[0].ndist = 1;
    /* an incomplete literal code of two symbols */
    bad[1].what = "an incomplete literal code of several symbols is refused";
    bad[1].lit[0] = bad[1].lit[256] = 2;
    bad[1].ndist = 1;
    /* no end of block */
    bad[2].what = "a block with no end symbol is refused";
    bad[2].lit[0] = bad[2].lit[1] = 1;
    bad[2].ndist = 1;
    /* an incomplete distance code of two symbols */
    bad[3].what = "an incomplete distance code of several symbols is refused";
    bad[3].lit[0] = bad[3].lit[256] = 1;
    bad[3].dist[0] = bad[3].dist[1] = 2;
    bad[3].ndist = 2;
    for (size_t i = 0; i < 4; ++i) {
        w = (Bits){0};
        dynamic_header(&w, 1, bad[i].lit, 257, bad[i].dist, bad[i].ndist);
        flush_bits(&w);
        deflate_file(&w);
        refused(bad[i].what);
    }
    /* an over subscribed distance code */
    uint8_t over[3] = {1, 1, 1};
    w = (Bits){0};
    dynamic_header(&w, 1, lit, 257, over, 3);
    flush_bits(&w);
    deflate_file(&w);
    refused("an over subscribed distance code is refused");
}

static void dynamic_headers(void) {
    Bits w;
    /* more literal codes or distance codes than the format has */
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 2, 2);
    put_bits(&w, 30, 5);
    put_bits(&w, 0, 5);
    put_bits(&w, 0, 4);
    flush_bits(&w);
    deflate_file(&w);
    refused("287 literal codes are refused");
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 2, 2);
    put_bits(&w, 0, 5);
    put_bits(&w, 30, 5);
    put_bits(&w, 0, 4);
    flush_bits(&w);
    deflate_file(&w);
    refused("31 distance codes are refused");
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 2, 2);
    flush_bits(&w);
    deflate_file(&w);
    refused("a dynamic header cut short is refused");
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 2, 2);
    put_bits(&w, 0, 5);
    put_bits(&w, 0, 5);
    put_bits(&w, 0, 4);
    put_bits(&w, 1, 3);
    flush_bits(&w);
    deflate_file(&w);
    refused("code length codes cut short are refused");

    /* the order of code length symbols is 16, 17, 18, 0: four codes of one bit are over subscribed, one is incomplete */
    static const unsigned shapes[2][4] = {{1, 1, 1, 1}, {1, 0, 0, 0}};
    for (int s = 0; s < 2; ++s) {
        w = (Bits){0};
        put_bits(&w, 1, 1);
        put_bits(&w, 2, 2);
        put_bits(&w, 0, 5);
        put_bits(&w, 0, 5);
        put_bits(&w, 0, 4);
        for (int i = 0; i < 4; ++i)
            put_bits(&w, shapes[s][i], 3);
        flush_bits(&w);
        deflate_file(&w);
        refused(s ? "an incomplete code length code is refused" : "an over subscribed code length code is refused");
    }
    /* symbols 18 and 0 of one bit each: '0' is symbol 0 and '1' is 18 */
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 2, 2);
    put_bits(&w, 0, 5);
    put_bits(&w, 0, 5);
    put_bits(&w, 0, 4);
    put_bits(&w, 0, 3);
    put_bits(&w, 0, 3);
    put_bits(&w, 1, 3);
    put_bits(&w, 1, 3);
    Bits base = w;
    put_code(&w, 1, 1);
    put_bits(&w, 127, 7);
    put_code(&w, 1, 1);
    put_bits(&w, 127, 7);
    flush_bits(&w);
    deflate_file(&w);
    refused("repeats that run past the code lengths are refused");
    w = base;
    put_code(&w, 1, 1);
    put_bits(&w, 127, 7);
    put_code(&w, 1, 1);
    put_bits(&w, 109, 7);
    flush_bits(&w);
    deflate_file(&w);
    refused("code lengths with no end symbol are refused");
    /* symbols 16 and 0: a repeat of the previous length with nothing before it */
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 2, 2);
    put_bits(&w, 0, 5);
    put_bits(&w, 0, 5);
    put_bits(&w, 0, 4);
    put_bits(&w, 1, 3);
    put_bits(&w, 0, 3);
    put_bits(&w, 0, 3);
    put_bits(&w, 1, 3);
    put_code(&w, 1, 1);
    put_bits(&w, 0, 2);
    flush_bits(&w);
    deflate_file(&w);
    refused("a repeat of a length that is not there is refused");
    /* the lengths of a literal code sent with repeats: 1, then 255 zeros as 18, 18 and 17, then 1 for the end of the
     * block, then 0 for the one distance, in a complete code length code of five symbols */
    uint8_t cl_lengths[19] = {0};
    cl_lengths[0] = 2;
    cl_lengths[1] = 2;
    cl_lengths[16] = 2;
    cl_lengths[17] = 3;
    cl_lengths[18] = 3;
    static const unsigned order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint8_t lit[257] = {0};
    lit[0] = 1;
    lit[256] = 1;
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 2, 2);
    put_bits(&w, 0, 5);
    put_bits(&w, 0, 5);
    put_bits(&w, 15, 4);
    for (int i = 0; i < 19; ++i)
        put_bits(&w, cl_lengths[order[i]], 3);
    emit(&w, cl_lengths, 19, 1);
    emit(&w, cl_lengths, 19, 18);
    put_bits(&w, 127, 7); /* 138 zeros */
    emit(&w, cl_lengths, 19, 18);
    put_bits(&w, 100, 7); /* 111 zeros */
    emit(&w, cl_lengths, 19, 17);
    put_bits(&w, 3, 3); /* 6 zeros: 255 in all */
    emit(&w, cl_lengths, 19, 1);
    emit(&w, cl_lengths, 19, 0);
    for (unsigned i = 0; i < 5; ++i)
        emit(&w, lit, 257, 0);
    emit(&w, lit, 257, 256);
    flush_bits(&w);
    static const uint8_t zeros[5] = {0, 0, 0, 0, 0};
    start(&file);
    header(&file, 4, 1, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "IDAT", zbuf, zlib_around(zbuf, &w, zeros, sizeof zeros));
    finish(&file);
    accepted("code lengths sent with repeats read");
    /* the same with a repeat of the previous length (16) where the lengths allow it: three zeros after a zero */
    w = (Bits){0};
    put_bits(&w, 1, 1);
    put_bits(&w, 2, 2);
    put_bits(&w, 0, 5);
    put_bits(&w, 0, 5);
    put_bits(&w, 15, 4);
    for (int i = 0; i < 19; ++i)
        put_bits(&w, cl_lengths[order[i]], 3);
    emit(&w, cl_lengths, 19, 1);
    emit(&w, cl_lengths, 19, 0);
    emit(&w, cl_lengths, 19, 16);
    put_bits(&w, 0, 2); /* the zero again, three times */
    emit(&w, cl_lengths, 19, 18);
    put_bits(&w, 127, 7);
    emit(&w, cl_lengths, 19, 18);
    put_bits(&w, 100, 7);
    emit(&w, cl_lengths, 19, 17);
    put_bits(&w, 0, 3); /* 3 zeros: 1 + 1 + 3 + 138 + 111 + 3 = 257 lengths so far, so the end symbol is the last */
    emit(&w, cl_lengths, 19, 1);
    emit(&w, cl_lengths, 19, 0);
    for (unsigned i = 0; i < 5; ++i)
        emit(&w, lit, 257, 0);
    emit(&w, lit, 257, 256);
    flush_bits(&w);
    start(&file);
    header(&file, 4, 1, 8, INST_PNG_GRAY, 0, 0, 0);
    chunk(&file, "IDAT", zbuf, zlib_around(zbuf, &w, zeros, sizeof zeros));
    finish(&file);
    refused("code lengths whose repeats put the end symbol in the wrong place are refused");
}

static void filters(void) {
    /* rows of 7 gray samples and of 5 RGBA pixels, filtered five ways, read back as they were */
    for (int kind = 0; kind < 2; ++kind) {
        uint32_t w = kind ? 5 : 7, h = 5;
        uint8_t depth = 8, type = kind ? INST_PNG_RGBA : INST_PNG_GRAY;
        size_t stride = inst_png_stride(w, depth, type), bpp = kind ? 4 : 1;
        uint8_t *rows = malloc(stride * h), *raw = malloc((stride + 1) * h);
        Test_Check(rows && raw, "rows to filter");
        fill(rows, stride * h, 5 + (unsigned)kind);
        for (uint32_t y = 0; y < h; ++y) {
            raw[y * (stride + 1)] = (uint8_t)y;
            for (size_t x = 0; x < stride; ++x) {
                int left = x >= bpp ? rows[y * stride + x - bpp] : 0, up = y ? rows[(y - 1) * stride + x] : 0,
                    corner = y && x >= bpp ? rows[(y - 1) * stride + x - bpp] : 0, predictor;
                int p = left + up - corner, pa = abs(p - left), pb = abs(p - up), pc = abs(p - corner);
                predictor = y == 0 ? 0 : y == 1 ? left : y == 2 ? up : y == 3 ? (left + up) / 2
                                                                                : pa <= pb && pa <= pc ? left : pb <= pc ? up : corner;
                raw[y * (stride + 1) + 1 + x] = (uint8_t)(rows[y * stride + x] - predictor);
            }
        }
        start(&file);
        header(&file, w, h, depth, type, 0, 0, 0);
        idat_stored(&file, raw, (stride + 1) * h);
        finish(&file);
        accepted("filtered rows read");
        Test_Check(!memcmp(png.rows, rows, stride * h), kind ? "an RGBA image filtered five ways" : "a gray image filtered five ways");
        raw[0] = 5;
        start(&file);
        header(&file, w, h, depth, type, 0, 0, 0);
        idat_stored(&file, raw, (stride + 1) * h);
        finish(&file);
        refused("a filter type past 4 is refused");
        free(rows);
        free(raw);
    }
    /* the Paeth predictor's three outcomes over many rows */
    uint8_t *rows = malloc(64 * 16), *raw = malloc(65 * 16);
    Test_Check(rows && raw, "rows for the Paeth filter");
    fill(rows, 64 * 16, 99);
    for (int y = 0; y < 16; ++y) {
        raw[y * 65] = 4;
        for (int x = 0; x < 64; ++x) {
            int left = x ? rows[y * 64 + x - 1] : 0, up = y ? rows[(y - 1) * 64 + x] : 0,
                corner = x && y ? rows[(y - 1) * 64 + x - 1] : 0, p = left + up - corner;
            int pa = abs(p - left), pb = abs(p - up), pc = abs(p - corner);
            int predictor = pa <= pb && pa <= pc ? left : pb <= pc ? up : corner;
            raw[y * 65 + 1 + x] = (uint8_t)(rows[y * 64 + x] - predictor);
        }
    }
    start(&file);
    header(&file, 64, 16, 8, INST_PNG_GRAY, 0, 0, 0);
    idat_stored(&file, raw, 65 * 16);
    finish(&file);
    accepted("Paeth rows read");
    Test_Check(!memcmp(png.rows, rows, 64 * 16), "with the pixels they were made from");
    free(rows);
    free(raw);
}

/* The private chunk is the reader's own allocation: the sanitizer run fails here if a release or a refusal keeps it. */
static void private_chunk_release(void) {
    uint8_t row[2] = {1, 2}, hidden[3] = {3, 4, 5}, *bytes;
    size_t size;
    InstPng image = {.width = 2, .height = 1, .depth = 8, .type = INST_PNG_GRAY, .rows = row, .stride = 2,
                     .extra = hidden, .extra_size = sizeof hidden};
    Test_Check(inst_png_write(&image, &bytes, &size) == 0, "a PNG with a private chunk");
    InstPng back;
    Test_Check(inst_png_read(bytes, size, &back) == 0 && back.extra_size == sizeof hidden, "the chunk is read");
    inst_png_free(&back);
    Test_Check(!back.extra && !back.extra_size, "and released");
    /* cut before IEND: the chunk was already read when the file is refused */
    Test_Check(inst_png_read(bytes, size - 12, &back) == -1 && !back.extra, "a refused file keeps nothing");
    free(bytes);
}

static void free_twice(void) {
    InstPng none = {0};
    inst_png_free(NULL);
    inst_png_free(&none);
    inst_png_free(&png);
    inst_png_free(&png);
    Test_Check(!png.rows, "freeing is safe at any time");
}

/**
 * Runs the PNG reader and writer checks.
 *
 * @return 0 when every check holds, the process exits at the first failure otherwise.
 */
int main(void)
{
    strides();
    round_trips();
    write_refusals();
    signature_and_chunks();
    palette_chunks();
    zlib_vectors();
    zlib_headers();
    stored_blocks();
    fixed_blocks();
    dynamic_blocks();
    dynamic_headers();
    filters();
    private_chunk_release();
    free_twice();
    return 0;
}
