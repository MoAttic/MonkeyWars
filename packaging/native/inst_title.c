/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "packaging/native/inst_title.h"
#include <stdlib.h>

#define ARCHIVE 0x200000u
#define TABLE_WORD 0
#define IMAGES_WORD 16
#define RECORD_BYTES 28

static uint32_t be32(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static int be16(const uint8_t *p) {
    return (int16_t)((uint16_t)p[0] << 8 | p[1]);
}

uint8_t *inst_title_decode(const uint8_t *rom, size_t size, int *width, int *height) {
    if (size < ARCHIVE + 4 * (IMAGES_WORD + 1))
        return NULL;
    const uint8_t *header = rom + ARCHIVE;
    const size_t table = be32(header + 4 * TABLE_WORD), images = be32(header + 4 * IMAGES_WORD);
    if (table >= size - ARCHIVE || images >= size - ARCHIVE || size - ARCHIVE - table < RECORD_BYTES)
        return NULL;
    /* the record: bits per pixel at 8, width at 10, height at 12, palette size at 14, image at 20, palette at 24 */
    const uint8_t *record = rom + ARCHIVE + table;
    const int bits = be16(record + 8), w = be16(record + 10), h = be16(record + 12), colours = be16(record + 14);
    const uint32_t image = be32(record + 20), palette = be32(record + 24);
    if (bits != 8 || w < 16 || h < 16 || w > INST_TITLE_MAX || h > INST_TITLE_MAX || colours < 1 || colours > 256)
        return NULL;
    const size_t base = ARCHIVE + images, room = size - base;
    const size_t stride = (size_t)((w + 7) & ~7);
    if (image > room || stride * (size_t)h > room - image || palette > room || 2u * (size_t)colours > room - palette)
        return NULL;
    uint8_t *out = malloc((size_t)w * (size_t)h * 4);
    if (!out)
        return NULL;
    uint8_t colour[256][3] = {{0}};
    for (int i = 0; i < colours; ++i) {
        const unsigned word = (unsigned)be16(rom + base + palette + 2u * (unsigned)i) & 0xffffu;
        colour[i][0] = (uint8_t)(((word >> 11) & 31) * 255 / 31);
        colour[i][1] = (uint8_t)(((word >> 6) & 31) * 255 / 31);
        colour[i][2] = (uint8_t)(((word >> 1) & 31) * 255 / 31);
    }
    for (int y = 0; y < h; ++y) {
        const uint8_t *src_row = rom + base + image + (size_t)y * stride;
        uint8_t *dst_row = out + (size_t)y * (size_t)w * 4u;
        for (int x = 0; x < w; ++x) {
            const uint8_t index = src_row[x];
            dst_row[4 * x] = colour[index][0];
            dst_row[4 * x + 1] = colour[index][1];
            dst_row[4 * x + 2] = colour[index][2];
            dst_row[4 * x + 3] = 255;
        }
    }
    *width = w;
    *height = h;
    return out;
}
