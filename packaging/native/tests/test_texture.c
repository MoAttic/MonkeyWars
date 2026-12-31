/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_texture.h"
#include "../../../tests/test_check.h"
#include <stdlib.h>
#include <string.h>

static void fill(uint8_t *p, size_t n, unsigned seed) {
    for (size_t i = 0; i < n; ++i) {
        seed = seed * 1664525u + 1013904223u;
        p[i] = (uint8_t)(seed >> 24U);
    }
}

/* A texture of the shape with random pixels and palette, through a PNG and back: the bytes must be the same. */
static void round_trip(unsigned bits, unsigned width, unsigned height, unsigned colors, const char *what) {
    size_t pixel_bytes = inst_texture_pixel_bytes(bits, width, height);
    uint8_t *pixels = malloc(pixel_bytes), *back = malloc(pixel_bytes + 1), palette[514], palette_back[514];
    Test_Check(pixels && back, what);
    fill(pixels, pixel_bytes, width * 7 + height); /* the padding of every row is random too */
    fill(palette, sizeof palette, colors + 3);
    uint8_t *png;
    size_t size;
    Test_Check(inst_texture_encode(bits, width, height, colors, pixels, colors ? palette : NULL, &png, &size) == 0, what);
    memset(back, 0xaa, pixel_bytes + 1);
    memset(palette_back, 0xaa, sizeof palette_back);
    Test_Check(inst_texture_decode(bits, width, height, colors, png, size, back, colors ? palette_back : NULL) == 0, what);
    Test_Check(!memcmp(pixels, back, pixel_bytes) && back[pixel_bytes] == 0xaa, what);
    const size_t palette_bytes = (size_t)2 * colors;
    Test_Check(!memcmp(palette, palette_back, palette_bytes) && palette_back[palette_bytes] == 0xaa, what);
    free(png);
    free(pixels);
    free(back);
}

/* The PNG a texture becomes: its kind, depth, palette and alpha. */
static InstPng look(unsigned bits, unsigned width, unsigned height, unsigned colors, const uint8_t *pixels,
                    const uint8_t *palette) {
    uint8_t *png;
    size_t size;
    InstPng image;
    Test_Check(inst_texture_encode(bits, width, height, colors, pixels, palette, &png, &size) == 0, "encode");
    Test_Check(inst_png_read(png, size, &image) == 0, "the file is a PNG");
    free(png);
    return image;
}

static void shapes(void) {
    static const unsigned bits[] = {4, 8, 16, 32};
    for (unsigned b = 0; b < 4; ++b) {
        Test_Check(inst_texture_convertible(bits[b], 1, 2, 0), "every depth converts");
        Test_Check(!inst_texture_convertible(bits[b], 0, 2, 0) && !inst_texture_convertible(bits[b], 2, 0, 0) &&
                       !inst_texture_convertible(bits[b], INST_PNG_MAX_SIDE + 1, 2, 0) &&
                       !inst_texture_convertible(bits[b], 2, INST_PNG_MAX_SIDE + 1, 0),
                   "a side of 0 or past the most does not");
    }
    Test_Check(!inst_texture_convertible(2, 4, 4, 0) && !inst_texture_convertible(24, 4, 4, 0), "other depths do not");
    Test_Check(inst_texture_convertible(4, 4, 4, 16) && !inst_texture_convertible(4, 4, 4, 17) &&
                   inst_texture_convertible(8, 4, 4, 256) && !inst_texture_convertible(8, 4, 4, 257),
               "a palette is at most one colour per index");
    Test_Check(!inst_texture_convertible(16, 4, 4, 1) && !inst_texture_convertible(32, 4, 4, 1), "wide pixels have no palette");
    Test_Check(inst_texture_convertible(4, 3, 3, 0) && inst_texture_convertible(8, 3, 3, 0) &&
                   inst_texture_convertible(16, 3, 3, 0) && inst_texture_convertible(32, 3, 3, 0),
               "an odd pixel count converts, the rows are padded");
    /* rows are padded to 8 bytes: (w + 7) & ~7 pixels at 8 bits, (w + 15) & ~15 at 4, (w + 3) & ~3 at 16, (w + 1) & ~1 at 32 */
    for (unsigned w = 1; w <= 70; ++w) {
        Test_Check(inst_texture_row_bytes(8, w) == ((w + 7) & ~7u) && inst_texture_row_bytes(4, w) == ((w + 15) & ~15u) / 2 &&
                       inst_texture_row_bytes(16, w) == (size_t)((w + 3) & ~3u) * 2 &&
                       inst_texture_row_bytes(32, w) == (size_t)((w + 1) & ~1u) * 4,
                   "the row stride of every width");
        Test_Check(inst_texture_row_bytes(8, w) % 8 == 0 && inst_texture_row_bytes(4, w) % 8 == 0 &&
                       inst_texture_row_bytes(16, w) % 8 == 0 && inst_texture_row_bytes(32, w) % 8 == 0,
                   "every row is a multiple of 8 bytes");
    }
    Test_Check(inst_texture_row_bytes(8, 284) == 288 && inst_texture_pixel_bytes(8, 284, 222) == 63936,
               "the cartridge's first 8 bit texture, 284 by 222, holds 288 * 222 bytes");
    Test_Check(inst_texture_row_bytes(8, 0) == 0 && inst_texture_pixel_bytes(8, 5, 0) == 0, "nothing in no pixels");
    Test_Check(inst_texture_pixel_bytes(4, 3, 2) == 16 && inst_texture_pixel_bytes(4, 3, 3) == 24 &&
                   inst_texture_pixel_bytes(8, 3, 3) == 24 && inst_texture_pixel_bytes(16, 3, 3) == 24 &&
                   inst_texture_pixel_bytes(32, 3, 3) == 48,
               "bytes of pixels");
}

static void round_trips(void) {
    round_trip(4, 4, 4, 0, "4 bit gray");
    round_trip(4, 3, 2, 0, "4 bit gray of odd width");
    round_trip(4, 3, 3, 0, "4 bit gray of odd width and odd pixel count");
    round_trip(4, 1, 1, 0, "a single 4 bit pixel");
    round_trip(4, 17, 3, 16, "4 bit indexed of 17 wide, padded to 32");
    round_trip(8, 284, 3, 0, "8 bit gray of 284 wide, padded to 288");
    round_trip(8, 13, 5, 40, "8 bit indexed of 13 wide, padded to 16");
    round_trip(8, 8, 2, 0, "8 bit gray that needs no padding");
    round_trip(16, 5, 3, 0, "16 bit colour of 5 wide, padded to 8");
    round_trip(32, 3, 3, 0, "32 bit colour of 3 wide, padded to 4");
    for (unsigned w = 1; w <= 33; ++w) {
        round_trip(4, w, 2, w % 2 ? 0 : 16, "4 bit of every width");
        round_trip(8, w, 2, w % 2 ? 0 : 200, "8 bit of every width");
        round_trip(16, w, 2, 0, "16 bit of every width");
        round_trip(32, w, 2, 0, "32 bit of every width");
    }
    round_trip(4, 5, 4, 16, "4 bit indexed with a full palette");
    round_trip(4, 6, 3, 5, "4 bit indexed with samples past the colours");
    round_trip(4, 7, 2, 1, "4 bit indexed with one colour");
    round_trip(8, 5, 3, 0, "8 bit gray");
    round_trip(8, 9, 9, 256, "8 bit indexed with a full palette");
    round_trip(8, 9, 9, 40, "8 bit indexed with samples past the colours");
    round_trip(16, 8, 8, 0, "16 bit colour");
    round_trip(16, 1, 1, 0, "a single 16 bit pixel");
    round_trip(32, 5, 3, 0, "32 bit colour");
    round_trip(8, INST_PNG_MAX_SIDE, 1, 0, "the widest row");
}

static void every_sixteen_bit_pixel(void) {
    uint8_t pixels[2 * 4096], back[2 * 4096];
    for (unsigned base = 0; base < 65536; base += 4096) {
        for (unsigned i = 0; i < 4096; ++i) {
            pixels[2 * (size_t)i] = (uint8_t)((base + i) >> 8U);
            pixels[2 * (size_t)i + 1] = (uint8_t)(base + i);
        }
        uint8_t *png;
        size_t size;
        Test_Check(inst_texture_encode(16, 4096, 1, 0, pixels, NULL, &png, &size) == 0 &&
                       inst_texture_decode(16, 4096, 1, 0, png, size, back, NULL) == 0 && !memcmp(pixels, back, sizeof pixels),
                   "every 5551 value comes back");
        free(png);
    }
}

static void png_contents(void) {
    /* rows of 8 bytes: 4 pixels of 4 bits are 2 bytes and 6 bytes of padding */
    uint8_t pixels[16] = {0x01, 0x23, 0, 0, 0, 0, 0, 0, 0x45, 0x67, 0, 0, 0, 0, 0, 0};
    uint8_t palette[6] = {0xf8, 0x01, 0x07, 0xc0, 0x00, 0x3f}; /* red opaque, green clear, blue opaque */
    InstPng image = look(4, 4, 2, 3, pixels, palette);
    Test_Check(image.type == INST_PNG_INDEXED && image.depth == 4 && image.width == 4 && image.height == 2 &&
                   image.palette_count == 16 && image.alpha_count == 3 && !image.extra && !image.extra_size,
               "an indexed texture is an indexed PNG of its own width with a palette for every index and no padding");
    Test_Check(image.rows[0] == 0x01 && image.rows[1] == 0x23 && image.rows[2] == 0x45 && image.rows[3] == 0x67,
               "the samples are the indices, high nibble first");
    Test_Check(image.palette[0] == 255 && image.palette[1] == 0 && image.palette[2] == 0 && image.alpha[0] == 255 &&
                   image.palette[3] == 0 && image.palette[4] == 0xff && image.alpha[1] == 0 && image.palette[5] == 0 &&
                   image.palette[8] == 255 && image.alpha[2] == 255 && image.palette[9] == 0,
               "the colours are widened and the alpha bit becomes 0 or 255");
    inst_png_free(&image);

    uint8_t gray8[16] = {0x01, 0x23, 0, 0, 0, 0, 0, 0, 0x45, 0x67, 0, 0, 0, 0, 0, 0};
    image = look(8, 2, 2, 0, gray8, NULL);
    Test_Check(image.type == INST_PNG_GRAY && image.depth == 8 && image.stride == 2 && image.rows[0] == 0x01 &&
                   image.rows[1] == 0x23 && image.rows[2] == 0x45 && image.rows[3] == 0x67 && !image.extra,
               "a texture with no palette is gray, 2 wide with its padding stripped");
    inst_png_free(&image);
    uint8_t gray4[16] = {0x01, 0, 0, 0, 0, 0, 0, 0, 0x23, 0, 0, 0, 0, 0, 0, 0};
    image = look(4, 2, 2, 0, gray4, NULL);
    Test_Check(image.type == INST_PNG_GRAY && image.depth == 4 && image.stride == 1 && image.rows[0] == 0x01 &&
                   image.rows[1] == 0x23,
               "4 bit gray keeps one row to a byte");
    inst_png_free(&image);

    uint8_t colour[8] = {0xf8, 0x41}; /* red 31, green 1, blue 0, alpha 1 */
    image = look(16, 1, 1, 0, colour, NULL);
    Test_Check(image.type == INST_PNG_RGBA && image.depth == 8 && image.rows[0] == 255 && image.rows[1] == 8 &&
                   image.rows[2] == 0 && image.rows[3] == 255,
               "a 16 bit texture is RGBA with each 5 bit channel widened");
    inst_png_free(&image);
    uint8_t clear[8] = {0};
    image = look(16, 1, 1, 0, clear, NULL);
    Test_Check(image.rows[3] == 0, "alpha bit 0 is clear");
    inst_png_free(&image);
    uint8_t rgba[8] = {1, 2, 3, 4};
    image = look(32, 1, 1, 0, rgba, NULL);
    Test_Check(image.type == INST_PNG_RGBA && !memcmp(image.rows, rgba, 4), "a 32 bit texture is its own bytes");
    inst_png_free(&image);
}

static void padding(void) {
    /* 8 bit, 3 wide and 2 high: rows of 8 bytes, 3 pixels and 5 bytes of padding */
    uint8_t zero[16] = {1, 2, 3, 0, 0, 0, 0, 0, 4, 5, 6, 0, 0, 0, 0, 0};
    InstPng image = look(8, 3, 2, 0, zero, NULL);
    Test_Check(image.width == 3 && image.stride == 3 && !memcmp(image.rows, "\1\2\3\4\5\6", 6) && !image.extra &&
                   !image.extra_size,
               "padding of zeros is stripped and leaves no trace");
    inst_png_free(&image);
    uint8_t marked[16] = {1, 2, 3, 7, 0, 0, 0, 0, 4, 5, 6, 0, 0, 0, 0, 9};
    image = look(8, 3, 2, 0, marked, NULL);
    Test_Check(image.stride == 3 && !memcmp(image.rows, "\1\2\3\4\5\6", 6) && image.extra_size == 10 &&
                   image.extra[0] == 7 && image.extra[9] == 9 && !image.extra[1],
               "padding that is not zero rides in the private chunk");
    inst_png_free(&image);
    /* 4 bit, 3 wide: 1.5 bytes of pixels, the other half byte and 6 bytes of padding */
    uint8_t half[8] = {0x12, 0x3a, 0, 0, 0, 0, 0, 0};
    image = look(4, 3, 1, 0, half, NULL);
    Test_Check(image.stride == 2 && image.rows[0] == 0x12 && image.rows[1] == 0x30 && image.extra_size == 7 &&
                   image.extra[0] == 0x0a,
               "the half byte after an odd 4 bit row is kept");
    inst_png_free(&image);
    /* 32 bit, 3 wide: 12 bytes of pixels and 4 of padding */
    uint8_t wide[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0, 0, 0, 0};
    image = look(32, 3, 1, 0, wide, NULL);
    Test_Check(image.stride == 12 && !memcmp(image.rows, wide, 12) && !image.extra, "a 32 bit row loses its 4 padding bytes");
    inst_png_free(&image);
    /* 284 wide at 8 bits: the first texture of the cartridge, rows of 288 bytes of which 4 are padding */
    uint8_t *big = calloc(288, 2);
    Test_Check(big != NULL, "two wide rows");
    for (unsigned i = 0; i < 284; ++i) {
        big[i] = (uint8_t)i;
        big[288 + i] = (uint8_t)(255 - i);
    }
    image = look(8, 284, 2, 0, big, NULL);
    Test_Check(image.stride == 284 && image.rows[283] == 27 && image.rows[284] == 255 && image.rows[284 + 283] == (uint8_t)(255 - 283) &&
                   !image.extra,
               "a row of 284 pixels is not sheared by the 4 bytes of padding");
    inst_png_free(&image);
    free(big);
}

/* A PNG of a given kind built by hand. */
static uint8_t *make_png(uint32_t w, uint32_t h, uint8_t depth, uint8_t type, size_t colors, size_t alpha, size_t *size) {
    InstPng image = {.width = w, .height = h, .depth = depth, .type = type, .stride = inst_png_stride(w, depth, type)};
    image.rows = calloc(image.stride, h);
    Test_Check(image.rows != NULL, "the rows of a built PNG");
    image.palette_count = colors;
    image.alpha_count = alpha;
    for (size_t i = 0; i < alpha; ++i)
        image.alpha[i] = (uint8_t)(i % 2 ? 0 : 255);
    uint8_t *bytes;
    Test_Check(inst_png_write(&image, &bytes, size) == 0, "build a PNG");
    free(image.rows);
    return bytes;
}

static void decode_refusals(void) {
    uint8_t pixels[64], palette[512];
    size_t size;
    uint8_t *png;
    memset(pixels, 0, sizeof pixels);

    png = make_png(4, 4, 8, INST_PNG_GRAY, 0, 0, &size);
    Test_Check(inst_texture_decode(8, 4, 4, 0, png, size, pixels, NULL) == 0, "a matching gray PNG decodes");
    Test_Check(inst_texture_decode(8, 5, 4, 0, png, size, pixels, NULL) == -1, "a wrong width is refused");
    Test_Check(inst_texture_decode(8, 4, 5, 0, png, size, pixels, NULL) == -1, "a wrong height is refused");
    Test_Check(inst_texture_decode(4, 4, 4, 0, png, size, pixels, NULL) == -1, "a wrong depth is refused");
    Test_Check(inst_texture_decode(8, 4, 4, 4, png, size, pixels, palette) == -1, "gray where indexed is expected is refused");
    Test_Check(inst_texture_decode(16, 4, 4, 0, png, size, pixels, NULL) == -1, "gray where colour is expected is refused");
    Test_Check(inst_texture_decode(8, 4, 4, 0, png, size - 1, pixels, NULL) == -1, "a truncated file is refused");
    free(png);

    png = make_png(4, 4, 8, INST_PNG_INDEXED, 4, 2, &size);
    Test_Check(inst_texture_decode(8, 4, 4, 4, png, size, pixels, palette) == 0, "a matching indexed PNG decodes");
    Test_Check(inst_texture_decode(8, 4, 4, 0, png, size, pixels, NULL) == -1, "indexed where gray is expected is refused");
    Test_Check(inst_texture_decode(8, 4, 4, 5, png, size, pixels, palette) == -1, "a palette shorter than the colours is refused");
    Test_Check(inst_texture_decode(8, 4, 4, 4, png, size, pixels, NULL) == -1, "no room for the palette is refused");
    /* the alpha of a colour with no tRNS entry is opaque, the two given are 255 and 0 */
    Test_Check(inst_texture_decode(8, 4, 4, 4, png, size, pixels, palette) == 0 && ((unsigned)palette[1] & 1u) &&
                   !((unsigned)palette[3] & 1u) && ((unsigned)palette[5] & 1u) && ((unsigned)palette[7] & 1u),
               "alpha bits follow tRNS and default to opaque");
    free(png);

    png = make_png(2, 2, 8, INST_PNG_RGB, 0, 0, &size);
    uint8_t wide[16];
    Test_Check(inst_texture_decode(32, 2, 2, 0, png, size, wide, NULL) == 0 && wide[3] == 255 && wide[7] == 255,
               "an RGB PNG reads as opaque 32 bit");
    Test_Check(inst_texture_decode(16, 2, 2, 0, png, size, wide, NULL) == 0 && ((unsigned)wide[1] & 1u), "and as opaque 16 bit");
    free(png);
    png = make_png(2, 2, 8, INST_PNG_RGBA, 0, 0, &size);
    Test_Check(inst_texture_decode(8, 2, 2, 0, png, size, wide, NULL) == -1, "colour where gray is expected is refused");
    free(png);

    Test_Check(inst_texture_decode(8, 4, 4, 0, (const uint8_t *)"not a png", 9, pixels, NULL) == -1, "a file that is no PNG is refused");
    Test_Check(inst_texture_decode(2, 3, 3, 0, (const uint8_t *)"", 0, pixels, NULL) == -1, "a shape that does not convert is refused");

    /* the private chunk must be the padding of this texture's rows and no other size: 8 bit 4 by 4 has 4 padding bytes a row */
    for (size_t extra_size = 0; extra_size <= 17; ++extra_size) {
        InstPng image = {.width = 4, .height = 4, .depth = 8, .type = INST_PNG_GRAY, .stride = 4};
        uint8_t rows[16] = {0}, tail[17] = {0};
        image.rows = rows;
        image.extra = extra_size ? tail : NULL;
        image.extra_size = extra_size;
        uint8_t *file;
        Test_Check(inst_png_write(&image, &file, &size) == 0, "a PNG with a private chunk");
        Test_Check((inst_texture_decode(8, 4, 4, 0, file, size, pixels, NULL) == 0) == (extra_size == 0 || extra_size == 16),
                   "the padding is none or 16 bytes");
        free(file);
    }
    /* no padding at all in 8 wide 8 bit rows: any private chunk is refused */
    InstPng exact = {.width = 8, .height = 1, .depth = 8, .type = INST_PNG_GRAY, .stride = 8};
    uint8_t exact_rows[8] = {0}, one[1] = {1};
    exact.rows = exact_rows;
    exact.extra = one;
    exact.extra_size = 1;
    uint8_t *file;
    Test_Check(inst_png_write(&exact, &file, &size) == 0 && inst_texture_decode(8, 8, 1, 0, file, size, pixels, NULL) == -1,
               "padding where there is none is refused");
    free(file);
    /* the padding is put back where it was */
    InstPng padded = {.width = 3, .height = 2, .depth = 8, .type = INST_PNG_GRAY, .stride = 3};
    uint8_t padded_rows[6] = {1, 2, 3, 4, 5, 6}, padding[10] = {7, 0, 0, 0, 0, 0, 0, 0, 0, 9};
    padded.rows = padded_rows;
    padded.extra = padding;
    padded.extra_size = 10;
    Test_Check(inst_png_write(&padded, &file, &size) == 0 && inst_texture_decode(8, 3, 2, 0, file, size, pixels, NULL) == 0 &&
                   !memcmp(pixels, "\1\2\3\7\0\0\0\0\4\5\6\0\0\0\0\11", 16),
               "padding goes back after each row");
    free(file);
}

static void alpha_threshold(void) {
    for (unsigned alpha = 0; alpha < 256; ++alpha) {
        InstPng image = {.width = 1, .height = 1, .depth = 8, .type = INST_PNG_RGBA, .stride = 4};
        uint8_t row[4] = {255, 255, 255, (uint8_t)alpha}, out[8];
        image.rows = row;
        uint8_t *png;
        size_t size;
        Test_Check(inst_png_write(&image, &png, &size) == 0 && inst_texture_decode(16, 1, 1, 0, png, size, out, NULL) == 0,
                   "an edited PNG decodes");
        Test_Check(((unsigned)out[1] & 1u) == (alpha >= 128 ? 1u : 0u), "the alpha bit is set from 128 up");
        free(png);
    }
}

static void encode_refusals(void) {
    uint8_t pixels[64] = {0}, palette[8] = {0}, *png = (uint8_t *)1;
    size_t size = 1;
    Test_Check(inst_texture_encode(2, 3, 3, 0, pixels, NULL, &png, &size) == -1 && !png && !size, "a shape that does not convert is refused");
    Test_Check(inst_texture_encode(8, 4, 4, 0, NULL, NULL, &png, &size) == -1, "no pixels is refused");
    Test_Check(inst_texture_encode(8, 4, 4, 4, pixels, NULL, &png, &size) == -1, "colours with no palette is refused");
    Test_Check(inst_texture_encode(8, 4, 4, 4, pixels, palette, &png, &size) == 0, "a palette is taken");
    free(png);
    Test_Check(inst_texture_decode(16, 4, 4, 0, NULL, 0, pixels, NULL) == -1, "no file is refused");
}

/* Sides of 0 or past the most, and a file cut short anywhere, are refused before a pixel is touched. */
static void hostile_inputs(void) {
    static const unsigned sides[] = {0, INST_PNG_MAX_SIDE + 1, UINT32_MAX};
    uint8_t pixels[64] = {0}, *png;
    size_t size;
    for (unsigned i = 0; i < sizeof sides / sizeof *sides; ++i) {
        Test_Check(inst_texture_encode(8, sides[i], 1, 0, pixels, NULL, &png, &size) == -1 && !png && !size &&
                       inst_texture_encode(8, 1, sides[i], 0, pixels, NULL, &png, &size) == -1 && !png && !size,
                   "a side out of range is not encoded");
        Test_Check(inst_texture_decode(8, sides[i], 1, 0, (const uint8_t *)"", 0, pixels, NULL) == -1 &&
                       inst_texture_decode(8, 1, sides[i], 0, (const uint8_t *)"", 0, pixels, NULL) == -1,
                   "a side out of range is not decoded");
    }
    png = make_png(4, 4, 8, INST_PNG_GRAY, 0, 0, &size);
    for (size_t cut = 0; cut < size; ++cut) {
        /* an exact size copy, so a read past the cut is a read past the buffer */
        uint8_t *shorter = malloc(cut ? cut : 1);
        Test_Check(shorter != NULL, "a truncated copy");
        memcpy(shorter, png, cut);
        Test_Check(inst_texture_decode(8, 4, 4, 0, shorter, cut, pixels, NULL) == -1, "a file cut short is refused");
        free(shorter);
    }
    free(png);
}

/**
 * Runs the texture mapping checks.
 *
 * @return 0 when every check holds, the process exits at the first failure otherwise.
 */
int main(void)
{
    shapes();
    round_trips();
    every_sixteen_bit_pixel();
    png_contents();
    padding();
    decode_refusals();
    alpha_threshold();
    encode_refusals();
    hostile_inputs();
    return 0;
}
