/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_texture.h"
#include <stdlib.h>
#include <string.h>

bool inst_texture_convertible(unsigned bits, unsigned width, unsigned height, unsigned colors) {
    if (bits != 4 && bits != 8 && bits != 16 && bits != 32)
        return false;
    if (!width || width > INST_PNG_MAX_SIDE || !height || height > INST_PNG_MAX_SIDE)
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

int inst_texture_encode(unsigned bits, unsigned width, unsigned height, unsigned colors, const uint8_t *pixels,
                        const uint8_t *palette, uint8_t **png, size_t *size) {
    *png = NULL;
    *size = 0;
    if (!inst_texture_convertible(bits, width, height, colors) || !pixels || (colors && !palette))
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
        for (unsigned x = 0; x < width; ++x) {
            if (bits == 4) {
                row[x / 2] = (uint8_t)((unsigned)row[x / 2] | nibble(src, x) << (x % 2 ? 0U : 4U));
            } else if (bits == 8) {
                row[x] = src[x];
            } else if (bits == 16) {
                unsigned v = halfword(src + 2 * (size_t)x);
                uint8_t *out = row + 4 * (size_t)x;
                out[0] = widen(v >> 11U & 31U);
                out[1] = widen(v >> 6U & 31U);
                out[2] = widen(v >> 1U & 31U);
                out[3] = v & 1U ? 255 : 0;
            } else {
                memcpy(row + 4 * (size_t)x, src + 4 * (size_t)x, 4);
            }
        }
        /* the bytes after the last pixel of the row: the half byte of an odd 4 bit row and the padding to 8 bytes */
        for (size_t t = 0; t < tail; ++t) {
            uint8_t value = (uint8_t)(t == 0 && partial ? (unsigned)src[used] & 15U : (unsigned)src[used + t]);
            extra[y * tail + t] = value;
            padded = padded || value != 0;
        }
    }
    if (colors) {
        image.palette_count = (size_t)1 << bits;
        image.alpha_count = colors;
        for (unsigned i = 0; i < colors; ++i) {
            unsigned v = halfword(palette + 2 * (size_t)i);
            uint8_t *out = image.palette + 3 * (size_t)i;
            out[0] = widen(v >> 11U & 31U);
            out[1] = widen(v >> 6U & 31U);
            out[2] = widen(v >> 1U & 31U);
            image.alpha[i] = v & 1U ? 255 : 0;
        }
    }
    if (padded) {
        image.extra = extra;
        image.extra_size = tail * height;
    }
    int result = inst_png_write(&image, png, size);
    free(image.rows);
    free(extra);
    return result;
}

int inst_texture_decode(unsigned bits, unsigned width, unsigned height, unsigned colors, const uint8_t *png,
                        size_t size, uint8_t *pixels, uint8_t *palette) {
    if (!inst_texture_convertible(bits, width, height, colors) || (colors && !palette))
        return -1;
    InstPng image;
    if (inst_png_read(png, size, &image))
        return -1;
    int result = -1;
    bool wide = bits >= 16;
    const int narrow_type = colors ? INST_PNG_INDEXED : INST_PNG_GRAY;
    bool type_ok = wide ? image.type == INST_PNG_RGBA || image.type == INST_PNG_RGB : image.type == narrow_type;
    size_t row_bytes = inst_texture_row_bytes(bits, width), used = (size_t)width * bits / 8;
    size_t partial = (size_t)width * bits % 8 != 0, tail = row_bytes - used;
    const unsigned depth = wide ? 8 : bits;
    if (image.width != width || image.height != height || !type_ok || image.depth != depth ||
        (colors && image.palette_count < colors) || (image.extra ? image.extra_size != tail * height : 0))
        goto done;
    size_t channels = image.type == INST_PNG_RGBA ? 4 : 3;
    memset(pixels, 0, inst_texture_pixel_bytes(bits, width, height));
    for (unsigned y = 0; y < height; ++y) {
        const uint8_t *row = image.rows + y * image.stride;
        uint8_t *dst = pixels + y * row_bytes;
        for (unsigned x = 0; x < width; ++x) {
            if (bits == 4) {
                dst[x / 2] = (uint8_t)((unsigned)dst[x / 2] | nibble(row, x) << (x % 2 ? 0U : 4U));
            } else if (bits == 8) {
                dst[x] = row[x];
            } else {
                const uint8_t *c = row + channels * x;
                unsigned alpha = channels == 4 ? c[3] : 255;
                if (bits == 16) {
                    unsigned v = (unsigned)c[0] >> 3U << 11U | (unsigned)c[1] >> 3U << 6U | (unsigned)c[2] >> 3U << 1U |
                                 (alpha >= 128 ? 1U : 0U);
                    dst[2 * (size_t)x] = (uint8_t)(v >> 8U);
                    dst[2 * (size_t)x + 1] = (uint8_t)v;
                } else {
                    memcpy(dst + 4 * (size_t)x, c, 3);
                    dst[4 * (size_t)x + 3] = (uint8_t)alpha;
                }
            }
        }
        if (image.extra)
            for (size_t t = 0; t < tail; ++t) {
                uint8_t value = image.extra[y * tail + t];
                dst[used + t] = (uint8_t)(t == 0 && partial ? (unsigned)dst[used] | ((unsigned)value & 15U) : value);
            }
    }
    if (colors) {
        /* the PLTE holds every index the sample can name, so a sample past the cartridge's colours still reads back */
        for (unsigned i = 0; i < colors; ++i) {
            unsigned alpha = i < image.alpha_count ? image.alpha[i] : 255;
            const uint8_t *c = image.palette + 3 * (size_t)i;
            unsigned v = (unsigned)c[0] >> 3U << 11U | (unsigned)c[1] >> 3U << 6U | (unsigned)c[2] >> 3U << 1U |
                         (alpha >= 128 ? 1U : 0U);
            palette[2 * (size_t)i] = (uint8_t)(v >> 8U);
            palette[2 * (size_t)i + 1] = (uint8_t)v;
        }
    }
    result = 0;
done:
    inst_png_free(&image);
    return result;
}
