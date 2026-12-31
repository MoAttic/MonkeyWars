/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_texture.h"
#include <stdlib.h>
#include <string.h>

bool inst_texture_convertible(unsigned bits, unsigned width, unsigned height, unsigned colors) {
    const bool narrow = bits == 4 || bits == 8;
    const bool wide = bits == 16 || bits == 32;
    if (!narrow && !wide)
        return false;
    const bool width_ok = width && width <= INST_PNG_MAX_SIDE;
    const bool height_ok = height && height <= INST_PNG_MAX_SIDE;
    if (!width_ok || !height_ok)
        return false;
    return bits >= 16 ? colors == 0 : colors <= 1U << bits;
}

size_t inst_texture_row_bytes(unsigned bits, unsigned width) {
    return ((size_t)width * bits + 63) / 64 * 8;
}

size_t inst_texture_pixel_bytes(unsigned bits, unsigned width, unsigned height) {
    return inst_texture_row_bytes(bits, width) * height;
}

static unsigned halfword(const uint8_t *p) {
    return (unsigned)p[0] << 8U | (unsigned)p[1];
}

static uint8_t widen(unsigned five) {
    return (uint8_t)(five << 3U | five >> 2U);
}

/* The sample x of a 4 bit row. */
static unsigned nibble(const uint8_t *row, unsigned x) {
    return x % 2 ? (unsigned)row[x / 2] & 15U : (unsigned)row[x / 2] >> 4U;
}

/* Widens the three 5 bit channels of an RGBA5551 halfword and returns its alpha byte. */
static uint8_t expand_5551(unsigned v, uint8_t *out) {
    out[0] = widen(v >> 11U & 31U);
    out[1] = widen(v >> 6U & 31U);
    out[2] = widen(v >> 1U & 31U);
    return v & 1U ? 255 : 0;
}

/* Writes one cartridge row as a PNG row. */
static void encode_row(unsigned bits, unsigned width, const uint8_t *src, uint8_t *row) {
    for (unsigned x = 0; x < width; ++x) {
        if (bits == 4) {
            row[x / 2] = (uint8_t)((unsigned)row[x / 2] | nibble(src, x) << (x % 2 ? 0U : 4U));
        } else if (bits == 8) {
            row[x] = src[x];
        } else if (bits == 16) {
            unsigned v = halfword(src + 2 * (size_t)x);
            uint8_t *out = row + 4 * (size_t)x;
            out[3] = expand_5551(v, out);
        } else {
            memcpy(row + 4 * (size_t)x, src + 4 * (size_t)x, 4);
        }
    }
}

/* Keeps the bytes after the last pixel of a row and tells whether any of them is not zero: the half byte of an odd 4 bit
 * row and the padding to 8 bytes. */
static bool keep_tail(const uint8_t *src, size_t used, size_t tail, size_t partial, uint8_t *extra) {
    bool padded = false;
    for (size_t t = 0; t < tail; ++t) {
        uint8_t value = (uint8_t)(t == 0 && partial ? (unsigned)src[used] & 15U : (unsigned)src[used + t]);
        extra[t] = value;
        padded = padded || value != 0;
    }
    return padded;
}

/* Fills the PNG palette from the cartridge palette. */
static void encode_palette(unsigned bits, unsigned colors, const uint8_t *palette, InstPng *image) {
    image->palette_count = (size_t)1 << bits;
    image->alpha_count = colors;
    for (unsigned i = 0; i < colors; ++i) {
        unsigned v = halfword(palette + 2 * (size_t)i);
        uint8_t *out = image->palette + 3 * (size_t)i;
        image->alpha[i] = expand_5551(v, out);
    }
}

int inst_texture_encode(unsigned bits, unsigned width, unsigned height, unsigned colors, const uint8_t *pixels,
                        const uint8_t *palette, uint8_t **png, size_t *size) {
    *png = NULL;
    *size = 0;
    const bool no_palette = colors && !palette;
    if (!inst_texture_convertible(bits, width, height, colors) || !pixels || no_palette)
        return -1;
    size_t row_bytes = inst_texture_row_bytes(bits, width), used = (size_t)width * bits / 8;
    size_t partial = (size_t)width * bits % 8 != 0, tail = row_bytes - used;
    InstPng image = {.width = width, .height = height, .depth = (uint8_t)(bits >= 16 ? 8 : bits)};
    if (bits >= 16)
        image.type = INST_PNG_RGBA;
    else
        image.type = colors ? INST_PNG_INDEXED : INST_PNG_GRAY;
    image.stride = inst_png_stride(width, image.depth, image.type);
    image.rows = calloc(image.stride, height);
    uint8_t *extra = calloc(tail * height + 1, 1);
    if (!image.rows || !extra) {
        free(image.rows);
        free(extra);
        return -1;
    }
    bool padded = false;
    for (unsigned y = 0; y < height; ++y) {
        uint8_t *row = image.rows + y * image.stride;
        const uint8_t *src = pixels + y * row_bytes;
        encode_row(bits, width, src, row);
        if (keep_tail(src, used, tail, partial, extra + y * tail))
            padded = true;
    }
    if (colors)
        encode_palette(bits, colors, palette, &image);
    if (padded) {
        image.extra = extra;
        image.extra_size = tail * height;
    }
    int result = inst_png_write(&image, png, size);
    free(image.rows);
    free(extra);
    return result;
}

/* Packs an 8 bit RGB sample and its alpha as RGBA5551. */
static unsigned pack_5551(const uint8_t *c, unsigned alpha) {
    return (unsigned)c[0] >> 3U << 11U | (unsigned)c[1] >> 3U << 6U | (unsigned)c[2] >> 3U << 1U |
           (alpha >= 128 ? 1U : 0U);
}

static void put_halfword(uint8_t *p, unsigned v) {
    p[0] = (uint8_t)(v >> 8U);
    p[1] = (uint8_t)v;
}

/* Tells whether a PNG holds the samples of this cartridge image. */
static bool png_matches(const InstPng *image, unsigned bits, unsigned width, unsigned height, unsigned colors) {
    const bool wide = bits >= 16;
    const int narrow_type = colors ? INST_PNG_INDEXED : INST_PNG_GRAY;
    const bool rgb = image->type == INST_PNG_RGBA || image->type == INST_PNG_RGB;
    const bool type_ok = wide ? rgb : image->type == narrow_type;
    const unsigned depth = wide ? 8 : bits;
    const bool size_ok = image->width == width && image->height == height;
    if (!size_ok || !type_ok || image->depth != depth)
        return false;
    if (colors && image->palette_count < colors)
        return false;
    const size_t tail = inst_texture_row_bytes(bits, width) - (size_t)width * bits / 8;
    return !image->extra || image->extra_size == tail * height;
}

/* Writes one PNG row as a cartridge row. */
static void decode_row(unsigned bits, unsigned width, size_t channels, const uint8_t *row, uint8_t *dst) {
    for (unsigned x = 0; x < width; ++x) {
        if (bits == 4) {
            dst[x / 2] = (uint8_t)((unsigned)dst[x / 2] | nibble(row, x) << (x % 2 ? 0U : 4U));
        } else if (bits == 8) {
            dst[x] = row[x];
        } else {
            const uint8_t *c = row + channels * x;
            unsigned alpha = channels == 4 ? c[3] : 255;
            if (bits == 16) {
                put_halfword(dst + 2 * (size_t)x, pack_5551(c, alpha));
            } else {
                memcpy(dst + 4 * (size_t)x, c, 3);
                dst[4 * (size_t)x + 3] = (uint8_t)alpha;
            }
        }
    }
}

/* Puts the kept bytes back after the last pixel of a row. */
static void restore_tail(const uint8_t *extra, size_t tail, size_t partial, uint8_t *end) {
    for (size_t t = 0; t < tail; ++t) {
        uint8_t value = extra[t];
        end[t] = (uint8_t)(t == 0 && partial ? (unsigned)end[0] | ((unsigned)value & 15U) : value);
    }
}

/* Writes the cartridge palette from the PNG palette. */
static void decode_palette(const InstPng *image, unsigned colors, uint8_t *palette) {
    for (unsigned i = 0; i < colors; ++i) {
        unsigned alpha = i < image->alpha_count ? image->alpha[i] : 255;
        const uint8_t *c = image->palette + 3 * (size_t)i;
        put_halfword(palette + 2 * (size_t)i, pack_5551(c, alpha));
    }
}

int inst_texture_decode(unsigned bits, unsigned width, unsigned height, unsigned colors, const uint8_t *png,
                        size_t size, uint8_t *pixels, uint8_t *palette) {
    const bool no_palette = colors && !palette;
    if (!inst_texture_convertible(bits, width, height, colors) || no_palette)
        return -1;
    InstPng image;
    if (inst_png_read(png, size, &image))
        return -1;
    int result = -1;
    size_t row_bytes = inst_texture_row_bytes(bits, width), used = (size_t)width * bits / 8;
    size_t partial = (size_t)width * bits % 8 != 0, tail = row_bytes - used;
    if (!png_matches(&image, bits, width, height, colors))
        goto done;
    size_t channels = image.type == INST_PNG_RGBA ? 4 : 3;
    memset(pixels, 0, inst_texture_pixel_bytes(bits, width, height));
    for (unsigned y = 0; y < height; ++y) {
        const uint8_t *row = image.rows + y * image.stride;
        uint8_t *dst = pixels + y * row_bytes;
        decode_row(bits, width, channels, row, dst);
        if (image.extra)
            restore_tail(image.extra + y * tail, tail, partial, dst + used);
    }
    /* the PLTE holds every index the sample can name, so a sample past the cartridge's colours still reads back */
    if (colors)
        decode_palette(&image, colors, palette);
    result = 0;
done:
    inst_png_free(&image);
    return result;
}
