/* SPDX-License-Identifier: GPL-3.0-or-later */
/* inst_texture.c: cartridge pixels to PNG and back, byte for byte, and what it refuses. */
#include "packaging/native/inst_texture.h"
#include "pwtc.h"

enum { MAX_PIXELS = 4096, MAX_PALETTE = 512 };

static void shapes(Digest *d) {
    static const struct {
        unsigned bits, width;
        size_t row;
    } rows[] = {{4, 1, 8},  {4, 16, 8},  {4, 17, 16}, {8, 1, 8},   {8, 9, 16},
                {16, 4, 8}, {16, 5, 16}, {32, 2, 8},  {32, 3, 16}, {8, 4096, 4096}};
    for (size_t i = 0; i < sizeof rows / sizeof *rows; ++i) {
        CHECK(inst_texture_row_bytes(rows[i].bits, rows[i].width) == rows[i].row);
        CHECK(inst_texture_pixel_bytes(rows[i].bits, rows[i].width, 3) == 3 * rows[i].row);
    }
    static const unsigned bad_bits[] = {0, 1, 2, 12, 24, 64};
    for (size_t i = 0; i < sizeof bad_bits / sizeof *bad_bits; ++i)
        CHECK(!inst_texture_convertible(bad_bits[i], 1, 1, 0));
    CHECK(!inst_texture_convertible(8, 0, 1, 0) && !inst_texture_convertible(8, 1, 0, 0));
    CHECK(!inst_texture_convertible(8, 4097, 1, 0) && !inst_texture_convertible(8, 1, 4097, 0));
    CHECK(inst_texture_convertible(8, 4096, 4096, 256) && !inst_texture_convertible(8, 1, 1, 257));
    CHECK(inst_texture_convertible(4, 1, 1, 16) && !inst_texture_convertible(4, 1, 1, 17));
    CHECK(!inst_texture_convertible(16, 1, 1, 1) && !inst_texture_convertible(32, 1, 1, 1));
    digest_value(d, 0);
}

/* Random cartridge bytes, padding included, through a PNG and back. */
static void round_trip(Digest *d, unsigned bits, unsigned width, unsigned height, unsigned colors,
                       uint32_t seed) {
    uint8_t pixels[MAX_PIXELS], palette[MAX_PALETTE], back[MAX_PIXELS], colours_back[MAX_PALETTE];
    const size_t size = inst_texture_pixel_bytes(bits, width, height);
    CHECK(size <= sizeof pixels);
    for (size_t i = 0; i < size; ++i)
        pixels[i] = (uint8_t)noise(&seed);
    for (size_t i = 0; i < 2 * (size_t)colors; ++i)
        palette[i] = (uint8_t)noise(&seed);
    uint8_t *png = NULL;
    size_t png_size = 0;
    CHECK(!inst_texture_encode(bits, width, height, colors, pixels, colors ? palette : NULL, &png,
                               &png_size));
    memset(back, pwtc_fill, sizeof back);
    memset(colours_back, pwtc_fill, sizeof colours_back);
    CHECK(!inst_texture_decode(bits, width, height, colors, png, png_size, back,
                               colors ? colours_back : NULL));
    CHECK(!memcmp(back, pixels, size));
    CHECK(!colors || !memcmp(colours_back, palette, 2 * (size_t)colors));
    digest_bytes(d, png, png_size);
    free(png);
}

static void round_trips(Digest *d) {
    static const unsigned widths[] = {1, 3, 5, 7, 8, 17, 33};
    static const unsigned heights[] = {1, 3};
    static const struct {
        unsigned bits, colors;
    } kinds[] = {{4, 0}, {4, 1}, {4, 16}, {8, 0}, {8, 3}, {8, 256}, {16, 0}, {32, 0}};
    const size_t before = pwtc_png_extras;
    for (size_t k = 0; k < sizeof kinds / sizeof *kinds; ++k)
        for (size_t w = 0; w < sizeof widths / sizeof *widths; ++w)
            for (size_t h = 0; h < sizeof heights / sizeof *heights; ++h)
                round_trip(d, kinds[k].bits, widths[w], heights[h], kinds[k].colors,
                           (uint32_t)(k * 97 + w * 11 + h + 1));
    /* random padding went through the private chunk, which inst_png_free alone does not release */
    CHECK(pwtc_png_extras > before);
}

static int decode(Digest *d, unsigned bits, unsigned width, unsigned height, unsigned colors,
                  const uint8_t *png, size_t size) {
    uint8_t pixels[MAX_PIXELS], palette[MAX_PALETTE];
    memset(pixels, pwtc_fill, sizeof pixels);
    memset(palette, pwtc_fill, sizeof palette);
    uint8_t *copy = exact_copy(png, size);
    const int rc = inst_texture_decode(bits, width, height, colors, copy, size, pixels,
                                       colors ? palette : NULL);
    free(copy);
    digest_value(d, rc);
    if (!rc) {
        digest_bytes(d, pixels, inst_texture_pixel_bytes(bits, width, height));
        digest_bytes(d, palette, 2 * (size_t)colors);
    }
    return rc;
}

static void refusals(Digest *d) {
    static const uint8_t zeros[64];
    static const uint8_t palette[4] = {0xF8, 0x01, 0x07, 0xC1};
    uint8_t *png = (uint8_t *)zeros;
    size_t size = 1;
    CHECK(inst_texture_encode(12, 1, 1, 0, zeros, NULL, &png, &size) == -1 && !png && !size);
    CHECK(inst_texture_encode(8, 1, 1, 0, NULL, NULL, &png, &size) == -1);
    CHECK(inst_texture_encode(8, 1, 1, 2, zeros, NULL, &png, &size) == -1);

    CHECK(!inst_texture_encode(8, 3, 2, 2, zeros, palette, &png, &size));
    CHECK(!decode(d, 8, 3, 2, 2, png, size));
    CHECK(decode(d, 8, 4, 2, 2, png, size) == -1);  /* width */
    CHECK(decode(d, 8, 3, 1, 2, png, size) == -1);  /* height */
    CHECK(decode(d, 4, 3, 2, 2, png, size) == -1);  /* depth */
    CHECK(decode(d, 8, 3, 2, 0, png, size) == -1);  /* gray wanted, indexed given */
    CHECK(decode(d, 16, 3, 2, 0, png, size) == -1); /* RGBA wanted */
    CHECK(inst_texture_decode(8, 3, 2, 2, png, size, (uint8_t[16]){0}, NULL) == -1);
    /* every truncation and every damaged byte of a file without the private chunk: refused, never a
     * bad read */
    for (size_t n = 0; n < size; ++n)
        CHECK(decode(d, 8, 3, 2, 2, png, n) == -1);
    for (size_t i = 0; i < size; ++i) {
        png[i] ^= 0x40u;
        CHECK(decode(d, 8, 3, 2, 2, png, size) == -1);
        png[i] ^= 0x40u;
    }
    free(png);

    /* a file with more palette entries than asked for reads, one with fewer does not */
    CHECK(!inst_texture_encode(4, 3, 1, 2, zeros, palette, &png, &size));
    CHECK(!decode(d, 4, 3, 1, 16, png, size));
    free(png);
    CHECK(!inst_texture_encode(8, 3, 1, 1, zeros, palette, &png, &size));
    CHECK(!decode(d, 8, 3, 1, 256, png, size));
    free(png);

    /* a private chunk that is not the row's 5 padding bytes long */
    uint8_t row[3] = {1, 2, 3}, chunk[6] = {4, 5, 6, 7, 8, 9};
    for (size_t length = 4; length <= 6; ++length) {
        const InstPng image = {.width = 3,
                               .height = 1,
                               .depth = 8,
                               .type = INST_PNG_GRAY,
                               .stride = 3,
                               .rows = row,
                               .extra = chunk,
                               .extra_size = length};
        CHECK(!inst_png_write(&image, &png, &size));
        CHECK(decode(d, 8, 3, 1, 0, png, size) == (length == 5 ? 0 : -1));
        free(png);
    }
}

static void scenario(Digest *d) {
    shapes(d);
    round_trips(d);
    refusals(d);
}

int main(void) {
    run_poisoned(scenario);
    return 0;
}
