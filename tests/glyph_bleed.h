/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef GLYPH_BLEED_H
#define GLYPH_BLEED_H

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "test_check.h"

/* Draws one glyph of an atlas the way the devices filter it and tells whether a part of another cell shows. The same quad is
 * drawn from two atlases that differ in every cell but its own, one with opaque neighbours and one with clear ones: a glyph
 * that reads its own cell alone gives the same bits from both. The filters are the trilinear one of the samplers, over image
 * levels that halve, and the sharp one of the glyph shader (triangle.frag) with the two taps of its drop shadow. */

enum { BLEED_LEVELS = 8, BLEED_CHANNELS = 4, BLEED_ALPHA = 3, BLEED_SIDE_MAX = 16384 };

/** One level of an atlas. */
typedef struct BleedLevel {
    float *texels; /* RGBA, 0 to 255 */
    size_t values;
    uint32_t width, height;
} BleedLevel;

/** An atlas with its smaller levels. */
typedef struct BleedAtlas {
    BleedLevel level[BLEED_LEVELS];
    int count;
} BleedAtlas;

/** The corners of a glyph in its atlas, 0 to 1. */
typedef struct BleedRect {
    float u0, v0, u1, v1;
} BleedRect;

static inline uint32_t Bleed_Half(uint32_t side) {
    return side > 1u ? side / 2u : 1u;
}

/** One value of a texel of a level, the nearest texel for a place outside. */
static inline float Bleed_Texel(const BleedLevel *level, long x, long y, size_t channel) {
    const long last_x = (long)level->width - 1, last_y = (long)level->height - 1;
    const long at_x = x < 0 ? 0 : x, at_y = y < 0 ? 0 : y;
    const size_t row = (size_t)(at_y > last_y ? last_y : at_y), column = (size_t)(at_x > last_x ? last_x : at_x);
    const size_t at = (row * level->width + column) * BLEED_CHANNELS + channel;
    Test_Check(at < level->values, "a sample lies in its level");
    return level->texels[at];
}

/** One value of a level: the mean of the four texels over it in the level above. */
static inline float Bleed_Mean(const BleedLevel *from, uint32_t width, size_t value) {
    const size_t texel = value / BLEED_CHANNELS, c = value % BLEED_CHANNELS;
    const long x = (long)(texel % width) * 2, y = (long)(texel / width) * 2;
    return (Bleed_Texel(from, x, y, c) + Bleed_Texel(from, x + 1, y, c) + Bleed_Texel(from, x, y + 1, c) +
            Bleed_Texel(from, x + 1, y + 1, c)) * 0.25f;
}

static inline BleedAtlas Bleed_Open(const uint8_t *rgba, uint32_t width, uint32_t height) {
    BleedAtlas atlas = {0};
    Test_Check(width > 0 && height > 0, "the atlas has texels");
    Test_Check(width <= BLEED_SIDE_MAX && height <= BLEED_SIDE_MAX, "a device takes an atlas of this size");
    for (; atlas.count < BLEED_LEVELS; ++atlas.count) {
        BleedLevel *level = &atlas.level[atlas.count];
        const BleedLevel *above = atlas.count > 0 ? level - 1 : nullptr;
        level->width = above ? Bleed_Half(above->width) : width;
        level->height = above ? Bleed_Half(above->height) : height;
        level->values = (size_t)level->width * level->height * BLEED_CHANNELS;
        level->texels = calloc(level->values, sizeof *level->texels);
        Test_Check(level->texels != nullptr, "a level of the atlas allocates");
        for (size_t i = 0; i < level->values; ++i)
            level->texels[i] = above ? Bleed_Mean(above, level->width, i) : (float)rgba[i];
    }
    return atlas;
}

static inline void Bleed_Close(BleedAtlas *atlas) {
    for (int i = 0; i < atlas->count; ++i)
        free(atlas->level[i].texels);
    *atlas = (BleedAtlas){0};
}

/** The bilinear filter of a sampler on one level. */
static inline void Bleed_Linear(const BleedLevel *level, float u, float v, float out[BLEED_CHANNELS]) {
    const float x = u * (float)level->width - 0.5f, y = v * (float)level->height - 0.5f;
    const long x0 = (long)floorf(x), y0 = (long)floorf(y);
    const float across = x - floorf(x), down = y - floorf(y);
    for (size_t c = 0; c < BLEED_CHANNELS; ++c) {
        const float top = Bleed_Texel(level, x0, y0, c) * (1.0f - across) + Bleed_Texel(level, x0 + 1, y0, c) * across;
        const float foot =
            Bleed_Texel(level, x0, y0 + 1, c) * (1.0f - across) + Bleed_Texel(level, x0 + 1, y0 + 1, c) * across;
        out[c] = top * (1.0f - down) + foot * down;
    }
}

static inline float Bleed_Step(float from, float to, float at) {
    const float t = fminf(fmaxf((at - from) / (to - from), 0.0f), 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

/** The alpha of the sharp filter of the glyph shader, glyph_alpha_smooth, on the first level. */
static inline float Bleed_Smooth(const BleedLevel *level, float u, float v) {
    const float x = fminf(fmaxf(u, 0.0f), 1.0f) * (float)level->width - 0.5f;
    const float y = fminf(fmaxf(v, 0.0f), 1.0f) * (float)level->height - 0.5f;
    const long x0 = (long)floorf(x), y0 = (long)floorf(y);
    const float across = Bleed_Step(0.16f, 0.84f, x - floorf(x)), down = Bleed_Step(0.16f, 0.84f, y - floorf(y));
    const float top = Bleed_Texel(level, x0, y0, BLEED_ALPHA) * (1.0f - across) +
                      Bleed_Texel(level, x0 + 1, y0, BLEED_ALPHA) * across;
    const float foot = Bleed_Texel(level, x0, y0 + 1, BLEED_ALPHA) * (1.0f - across) +
                       Bleed_Texel(level, x0 + 1, y0 + 1, BLEED_ALPHA) * across;
    return top * (1.0f - down) + foot * down;
}

/** Says whether one sample of the glyph differs between the atlases, and adds the alpha it has to the ink. */
static inline bool Bleed_SampleDiffers(const BleedAtlas *marked, const BleedAtlas *clear, float u, float v, int deepest,
                                       float *ink) {
    float a[BLEED_CHANNELS], b[BLEED_CHANNELS];
    Bleed_Linear(&marked->level[0], u, v, a);
    Bleed_Linear(&clear->level[0], u, v, b);
    *ink += b[BLEED_ALPHA];
    for (size_t c = 0; c < BLEED_CHANNELS; ++c)
        if (a[c] != b[c])
            return true;
    /* A gutter has the colour of its own cell, so on the smaller levels the coverage alone tells the cells apart. */
    for (int i = 1; i <= deepest; ++i) {
        Bleed_Linear(&marked->level[i], u, v, a);
        Bleed_Linear(&clear->level[i], u, v, b);
        if (a[BLEED_ALPHA] != b[BLEED_ALPHA])
            return true;
    }
    /* The glyph and the two taps of its shadow, 0.85 texels across and 0.95 down and 1.55 times that. */
    static const float taps[] = {0.0f, 1.0f, 1.55f};
    for (size_t i = 0; i < sizeof taps / sizeof taps[0]; ++i) {
        const float tap_u = u - 0.85f * taps[i] / (float)clear->level[0].width;
        const float tap_v = v - 0.95f * taps[i] / (float)clear->level[0].height;
        if (Bleed_Smooth(&marked->level[0], tap_u, tap_v) != Bleed_Smooth(&clear->level[0], tap_u, tap_v))
            return true;
    }
    return false;
}

/**
 * Draws a glyph from both atlases and tells whether any sample of it differs. The samples lie in the middle of each pixel and
 * on its edges, where a multisampled target takes them, and on each level the size of the quad reads.
 * @param marked The atlas with opaque neighbours.
 * @param clear The atlas with clear neighbours.
 * @param rect The corners of the glyph in the atlas.
 * @param width The width of the quad on the target in pixels.
 * @param height The height of the quad on the target in pixels.
 * @return True when a part of another cell shows.
 */
static inline bool Bleed_Shows(const BleedAtlas *marked, const BleedAtlas *clear, BleedRect rect, float width,
                               float height) {
    const float across = (rect.u1 - rect.u0) * (float)clear->level[0].width / width;
    const float down = (rect.v1 - rect.v0) * (float)clear->level[0].height / height;
    const float texels = fmaxf(fmaxf(across, down), 1.0f);
    const int deepest = (int)ceilf(log2f(texels) - 1e-3f);
    Test_Check(deepest < clear->count, "the atlas has every level the quad reads");
    const int columns = (int)ceilf(width * 2.0f), rows = (int)ceilf(height * 2.0f);
    float ink = 0.0f;
    bool shows = false;
    for (int y = 0; y <= rows; ++y)
        for (int x = 0; x <= columns; ++x) {
            const float u = rect.u0 + (rect.u1 - rect.u0) * (float)x / (float)columns;
            const float v = rect.v0 + (rect.v1 - rect.v0) * (float)y / (float)rows;
            shows = Bleed_SampleDiffers(marked, clear, u, v, deepest, &ink) || shows;
        }
    Test_Check(ink > 0.0f, "the glyph itself is drawn");
    return shows;
}

/** A grid of cells in an atlas and the glyph that is left as it is. */
typedef struct BleedGrid {
    uint32_t columns, rows, cell_w, cell_h, gutter;
    unsigned keep;
} BleedGrid;

/** Sets the alpha of every texel of every cell but one. The gutters stay. */
static inline void Bleed_FillOthers(uint8_t *rgba, const BleedGrid *grid, uint8_t alpha) {
    const uint32_t pitch_w = grid->cell_w + 2u * grid->gutter, pitch_h = grid->cell_h + 2u * grid->gutter;
    for (unsigned cell = 0; cell < grid->columns * grid->rows; ++cell) {
        if (cell == grid->keep)
            continue;
        const size_t x0 = (size_t)(cell % grid->columns) * pitch_w + grid->gutter;
        const size_t y0 = (size_t)(cell / grid->columns) * pitch_h + grid->gutter;
        for (size_t y = y0; y < y0 + grid->cell_h; ++y)
            for (size_t x = x0; x < x0 + grid->cell_w; ++x)
                rgba[(y * grid->columns * pitch_w + x) * 4u + 3u] = alpha;
    }
}

#endif
