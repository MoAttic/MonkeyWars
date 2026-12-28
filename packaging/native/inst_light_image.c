/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The writer of inst_light_image.h. */
#include "packaging/native/inst_light_image.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_zip.h"
#include "shimmy/payload.h"

enum {
    FILTERS = 5,          /* none, west, north, their mean, and the nearest of three */
    SIDE_MOST = 16384,
    ADLER = 65521,
    ADLER_RUN = 5552,     /* the most bytes whose sums stay inside 32 bits */
    FRAME_HEAD = 10,      /* bytes around the deflate stream of a payload */
    FRAME_TAIL = 8,
    CHUNK = 12
};

static void put_word(uint8_t *at, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) at[i] = (uint8_t)(value >> (24u - 8u * i));
}

static uint32_t adler_of(const uint8_t *bytes, size_t size)
{
    uint32_t a = 1, b = 0;
    while (size) {
        const size_t run = size < ADLER_RUN ? size : ADLER_RUN;
        for (size_t i = 0; i < run; ++i) {
            a += bytes[i];
            b += a;
        }
        a %= ADLER;
        b %= ADLER;
        bytes += run;
        size -= run;
    }
    return b << 16u | a;
}

/** Gives the one of three neighbours that lies nearest to their slope. */
static int nearest_of(int west, int north, int corner)
{
    const int slope = west + north - corner, a = abs(slope - west), b = abs(slope - north), c = abs(slope - corner);
    if (a <= b && a <= c) return west;
    return b <= c ? north : corner;
}

/** Gives what a filter takes off a byte. */
static int guess_of(unsigned filter, int west, int north, int corner)
{
    switch (filter) {
    case 0: return 0;
    case 1: return west;
    case 2: return north;
    case 3: return (west + north) / 2;
    default: return nearest_of(west, north, corner);
    }
}

/** Filters a row and tells how much is left of it. above is nullptr for the first row. */
static uint64_t filter_row(uint8_t *out, const uint8_t *row, const uint8_t *above, size_t stride, size_t step, unsigned filter)
{
    uint64_t left = 0;
    for (size_t i = 0; i < stride; ++i) {
        const int west = i >= step ? row[i - step] : 0;
        const int north = above ? above[i] : 0;
        const int corner = above && i >= step ? above[i - step] : 0;
        out[i] = (uint8_t)(row[i] - guess_of(filter, west, north, corner));
        left += out[i] < 128 ? out[i] : 256u - out[i];
    }
    return left;
}

/** Filters every row in the way that leaves the least. Each row stands behind a byte that names its filter. */
static uint8_t *filtered(uint32_t height, size_t stride, size_t step, const uint8_t *pixels)
{
    uint8_t *out = malloc((stride + 1) * height), *tried = malloc(stride);
    for (size_t y = 0; out && tried && y < height; ++y) {
        uint8_t *line = out + y * (stride + 1);
        const uint8_t *row = pixels + y * stride, *above = y ? row - stride : nullptr;
        uint64_t best = UINT64_MAX;
        for (unsigned filter = 0; filter < FILTERS && best; ++filter) {
            const uint64_t left = filter_row(tried, row, above, stride, step, filter);
            if (left >= best) continue;
            best = left;
            line[0] = (uint8_t)filter;
            memcpy(line + 1, tried, stride);
        }
    }
    if (!tried) {
        free(out);
        out = nullptr;
    }
    free(tried);
    return out;
}

/** Closes the chunk at a place whose data stands there. Gives the place behind it. */
static uint8_t *end_chunk(uint8_t *at, const char *type, size_t size)
{
    put_word(at, (uint32_t)size);
    memcpy(at + 4, type, 4);
    put_word(at + 8 + size, inst_zip_crc32(at + 4, size + 4));
    return at + CHUNK + size;
}

uint8_t *inst_light_image_write(uint32_t width, uint32_t height, size_t channels, const uint8_t *pixels, size_t *size)
{
    static const uint8_t mark[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    static const uint8_t types[5] = {0, 0, 0, 2, 6};
    *size = 0;
    const bool wide = width && width <= SIDE_MOST, high = height && height <= SIDE_MOST, known = channels == 1 || channels == 3 || channels == 4;
    if (!wide || !high || !known) return nullptr;
    const size_t stride = width * channels, raw = (stride + 1) * height;
    uint8_t *lines = filtered(height, stride, channels, pixels), *packed = nullptr, *out = nullptr;
    size_t packed_size = 0;
    if (lines && shimmy_payload_compress(lines, raw, &packed, &packed_size) == SHIMMY_PAYLOAD_OK) {
        const size_t stream = packed_size - FRAME_HEAD - FRAME_TAIL;
        out = malloc(sizeof mark + (size_t)3 * CHUNK + 13 + 2 + stream + 4);
        if (out) {
            memcpy(out, mark, sizeof mark);
            uint8_t *at = out + sizeof mark, *body = at + 8;
            put_word(body, width);
            put_word(body + 4, height);
            memcpy(body + 8, (const uint8_t[]){8, types[channels], 0, 0, 0}, 5);
            at = end_chunk(at, "IHDR", 13);
            body = at + 8;
            body[0] = 0x78;
            body[1] = 0x01;
            memcpy(body + 2, packed + FRAME_HEAD, stream);
            put_word(body + 2 + stream, adler_of(lines, raw));
            at = end_chunk(at, "IDAT", stream + 6);
            at = end_chunk(at, "IEND", 0);
            *size = (size_t)(at - out);
        }
    }
    shimmy_payload_free(packed);
    free(lines);
    return out;
}
