/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_title.h"
#include <stdlib.h>

#define ARCHIVE 0x200000u
#define TABLE_WORD 0
#define IMAGES_WORD 16
#define RECORD_BYTES 28

static uint32_t be32(const uint8_t *p) {
    return (uint32_t)p[0] << 24U | (uint32_t)p[1] << 16U | (uint32_t)p[2] << 8U | (uint32_t)p[3];
}

static int be16(const uint8_t *p) {
    return (int16_t)(uint16_t)((unsigned)p[0] << 8U | (unsigned)p[1]);
}

static bool title_shape(int bits, int w, int h, int colours) {
    const bool paletted = bits == 8 && colours >= 1 && colours <= 256;
    const bool wide_enough = w >= 16 && h >= 16;
    const bool small_enough = w <= INST_TITLE_MAX && h <= INST_TITLE_MAX;
    return paletted && wide_enough && small_enough;
}

/* Turns colours big endian 5551 words into RGB. */
static void read_colours(const uint8_t *words, int colours, uint8_t colour[static 256][3]) {
    for (int i = 0; i < colours; ++i) {
        const unsigned word = (unsigned)be16(words + (size_t)2 * (unsigned)i) & 0xffffU;
        colour[i][0] = (uint8_t)(((word >> 11U) & 31U) * 255U / 31U);
        colour[i][1] = (uint8_t)(((word >> 6U) & 31U) * 255U / 31U);
        colour[i][2] = (uint8_t)(((word >> 1U) & 31U) * 255U / 31U);
    }
}

uint8_t *inst_title_decode(const uint8_t *rom, size_t size, int *width, int *height) {
    if (size < ARCHIVE + (size_t)4 * (IMAGES_WORD + 1))
        return NULL;
    const uint8_t *header = rom + ARCHIVE;
    const size_t table = be32(header + (size_t)4 * TABLE_WORD), images = be32(header + (size_t)4 * IMAGES_WORD);
    if (table >= size - ARCHIVE || images >= size - ARCHIVE || size - ARCHIVE - table < RECORD_BYTES)
        return NULL;
    /* the record: bits per pixel at 8, width at 10, height at 12, palette size at 14, image at 20, palette at 24 */
    const uint8_t *record = rom + ARCHIVE + table;
    const int bits = be16(record + 8), w = be16(record + 10), h = be16(record + 12), colours = be16(record + 14);
    const uint32_t image = be32(record + 20), palette = be32(record + 24);
    if (!title_shape(bits, w, h, colours))
        return NULL;
    const size_t base = ARCHIVE + images, room = size - base;
    const size_t stride = ((size_t)w + 7U) & ~(size_t)7U;
    const bool image_out = image > room || stride * (size_t)h > room - image;
    const bool palette_out = palette > room || 2u * (size_t)colours > room - palette;
    if (image_out || palette_out)
        return NULL;
    uint8_t *out = malloc((size_t)w * (size_t)h * 4);
    if (!out)
        return NULL;
    uint8_t colour[256][3] = {{0}};
    read_colours(rom + base + palette, colours, colour);
    for (int y = 0; y < h; ++y) {
        const uint8_t *src_row = rom + base + image + (size_t)y * stride;
        uint8_t *dst_row = out + (size_t)y * (size_t)w * 4u;
        for (int x = 0; x < w; ++x) {
            const uint8_t index = src_row[x];
            uint8_t *dst = dst_row + (size_t)4 * (size_t)x;
            dst[0] = colour[index][0];
            dst[1] = colour[index][1];
            dst[2] = colour[index][2];
            dst[3] = 255;
        }
    }
    *width = w;
    *height = h;
    return out;
}
