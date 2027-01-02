/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How 16 pixels at once read an image, for the colors of a draw (soft_shade.c) and for its
 * light (soft_light.c).
 */
#ifndef SOFT_SAMPLE_H
#define SOFT_SAMPLE_H

#include "soft/soft_float.h"
#include "soft/soft_raster.h"

/** One over the brightest channel. */
static constexpr float UNIT = 1.0f / 255.0f;

/** The color of every lane, straight alpha, one whole for each channel. */
typedef struct Color {
    Floats c[CHANNELS];
} Color;

/** A place in an image for every lane. */
typedef struct Place {
    Floats u, v;
} Place;

/** 16 pixels on their way to the picture. */
typedef struct Fragment {
    const Paint *paint;
    const Triangle *triangle;
    Words live;    /* all bits for a pixel that shows */
    Floats stored; /* the depth that the canvas has there */
    Floats depth, w;
    Place at;     /* before the tile shift */
    Color shade;  /* what the combiner reads as the color of the vertices */
    Color vertex; /* that color itself, of a lit draw alone */
    uint32_t x, y;
} Fragment;

/** Brings a coordinate near the image, where its texel has a small number. */
SOFT_INLINED Floats near_image(Floats at, uint32_t wrap) {
    if (wrap == R_WRAP_REPEAT)
        return at - floor_of(at);
    if (wrap == R_WRAP_MIRROR)
        return at - 2.0f * floor_of(at * 0.5f);
    return least(most(at, all_of(-1.0f)), all_of(2.0f));
}

/** The number of a texel inside an image side, for one that lies at most a texel outside of what
 * near_image gives. */
SOFT_INLINED Signs wrap_texel(Signs at, uint32_t size, uint32_t wrap) {
    const int32_t side = (int32_t)size;
    if (wrap == R_WRAP_REPEAT) {
        at += (at < 0) & side;
        at -= (at >= side) & side;
    } else if (wrap == R_WRAP_MIRROR) {
        const Signs over = at >= side;
        at = (at & ~over) | ((2 * side - 1 - at) & over);
        const Signs under = at < 0;
        at = (at & ~under) | ((-1 - at) & under);
    }
    at &= at > 0;
    const Signs past = at >= side;
    return (at & ~past) | ((side - 1) & past);
}

/** Reads one texel for every lane. */
SOFT_INLINED Color texel_at(const SoftLevel *level, const R_SamplerState *wraps, Signs x, Signs y) {
    const Signs column = wrap_texel(x, level->width, wraps->wrap_u);
    const Signs row = wrap_texel(y, level->height, wraps->wrap_v);
    uint32_t number[CHUNK];
    uint32_t texel[CHUNK];
    const Words at = (Words)row * level->width + (Words)column;
    memcpy(number, &at, sizeof number);
    for (size_t i = 0; i < CHUNK; i++)
        memcpy(&texel[i], level->texels + (size_t)number[i] * sizeof texel[i], sizeof texel[i]);
    Words bits;
    memcpy(&bits, texel, sizeof bits);
    Color out;
    for (uint32_t c = 0; c < CHANNELS; c++)
        out.c[c] = __builtin_convertvector((Signs)(bits >> (c * 8u) & BRIGHT), Floats) * UNIT;
    return out;
}

/** A place in texels, half a texel back: the texel up and left of it, and the way to the next. */
typedef struct Cell {
    Signs x, y;
    Floats across, down;
} Cell;

SOFT_INLINED Cell cell_at(const SoftLevel *level, const R_SamplerState *wraps, const Place *at) {
    const Floats x = near_image(at->u, wraps->wrap_u) * (float)level->width - 0.5f;
    const Floats y = near_image(at->v, wraps->wrap_v) * (float)level->height - 0.5f;
    const Floats left = floor_of(x);
    const Floats top = floor_of(y);
    return (Cell){.x = whole(left), .y = whole(top), .across = x - left, .down = y - top};
}

/** The mix of the four texels around a place. */
SOFT_INLINED Color sample_smooth(const SoftLevel *level, const R_SamplerState *wraps,
                                 const Place *at) {
    const Cell cell = cell_at(level, wraps, at);
    const Color taps[2][2] = {
        {texel_at(level, wraps, cell.x, cell.y), texel_at(level, wraps, cell.x + 1, cell.y)},
        {texel_at(level, wraps, cell.x, cell.y + 1),
         texel_at(level, wraps, cell.x + 1, cell.y + 1)}};
    Color out;
    for (size_t c = 0; c < CHANNELS; c++)
        out.c[c] = mix(mix(taps[0][0].c[c], taps[0][1].c[c], cell.across),
                       mix(taps[1][0].c[c], taps[1][1].c[c], cell.across), cell.down);
    return out;
}

/** The legacy three point filter (filter3point): the nearer half of the cell that a diagonal cuts,
 * from its corner along its two sides. */
SOFT_INLINED Color sample_three(const SoftLevel *level, const R_SamplerState *wraps,
                                const Place *at) {
    const Cell cell = cell_at(level, wraps, at);
    const Words far = (Words)(cell.across + cell.down >= 1.0f);
    const Signs one = (Signs)(far & 1u); /* 1 in the lower right half */
    const Color corner = texel_at(level, wraps, cell.x + one, cell.y + one);
    const Color beside = texel_at(level, wraps, cell.x + 1 - one, cell.y + one);
    const Color under = texel_at(level, wraps, cell.x + one, cell.y + 1 - one);
    const Floats across = pick(far, 1.0f - cell.across, cell.across);
    const Floats down = pick(far, 1.0f - cell.down, cell.down);
    Color out;
    for (size_t c = 0; c < CHANNELS; c++)
        out.c[c] =
            corner.c[c] + across * (beside.c[c] - corner.c[c]) + down * (under.c[c] - corner.c[c]);
    return out;
}

/** The texel of an image under the filter of the draw. */
SOFT_INLINED Color sample_image(const Fragment *f, const SoftImage *image, const Place *at) {
    const Paint *paint = f->paint;
    const R_SamplerState *wraps = &paint->state.sampler;
    if (paint->three_point)
        return sample_three(&image->level[0], wraps, at);
    const float here[3] = {f->w[CHUNK / 2], f->at.u[CHUNK / 2], f->at.v[CHUNK / 2]};
    if (paint->smooth)
        return sample_smooth(level_near(f->triangle, image, paint->shift, here), wraps, at);
    const SoftLevel *level = &image->level[0];
    const Floats x = near_image(at->u, wraps->wrap_u) * (float)level->width;
    const Floats y = near_image(at->v, wraps->wrap_v) * (float)level->height;
    return texel_at(level, wraps, whole(floor_of(x)), whole(floor_of(y)));
}

/** The texel of the surface, faded into that of the next image (surface_texel). */
SOFT_INLINED Color surface_texel(const Fragment *f) {
    const Paint *paint = f->paint;
    const Place at = {f->at.u * paint->shift[0], f->at.v * paint->shift[1]};
    Color here = sample_image(f, paint->image, &at);
    if (paint->share > 0.0f) {
        const Color next = sample_image(f, paint->next, &at);
        for (size_t c = 0; c < CHANNELS; c++)
            here.c[c] = mix(here.c[c], next.c[c], all_of(paint->share));
    }
    return here;
}

#endif
