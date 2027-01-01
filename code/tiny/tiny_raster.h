/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The inner half of the picture of the Tiny benchmark: it fills the rows of triangles that
 * tiny_view.c has placed on the screen. Two bands of rows never write one pixel, so they may run at
 * once. A pixel gets the same color whatever the bands are and whatever order the solid layers
 * come in.
 */
#ifndef TINY_RASTER_H
#define TINY_RASTER_H

#include <stddef.h>
#include <stdint.h>

#include "tiny/tiny_view.h"

/** What changes over a triangle: the depth, one over w, and the rest divided by w. */
enum { AT_DEPTH, AT_INVERSE, AT_U, AT_V, AT_RED, AT_GREEN, AT_BLUE, AT_ALPHA, VALUES };
/** The color channels of a pixel. */
enum { RED, GREEN, BLUE, ALPHA, CHANNELS };
/** The corners of a triangle. */
enum { CORNERS = 3 };
/** The brightest channel. */
enum { BRIGHT = 255 };

/** A texture with what its sampler needs. */
typedef struct Image {
    const uint8_t *texels;
    uint32_t width, height;
    uint32_t row_bits; /* the width is 2 to the power of this */
    bool clamp_u, clamp_v, smooth;
} Image;

/** The fog of a pass. The factor grows from 0 at near_at to 1 after a depth of one over scale. */
typedef struct Fog {
    bool on;
    bool soft; /* the enhanced fog, whose two ends are rounded off */
    float near_at, scale;
    uint16_t color[CHANNELS];
} Fog;

/** The rows of one band. The color has the whole picture, and the rest the band alone. */
typedef struct Canvas {
    uint32_t width;
    uint32_t *pixels;
    size_t start; /* the first pixel of the band */
    float *depth;
    uint8_t *owner; /* the number of the sorted layer that set the depth of a pixel */
} Canvas;

/** Everything that stays the same over a batch. */
typedef struct Paint {
    Image image;
    Fog fog;
    uint32_t left, top, right, bottom; /* the pixels that may change */
    float view_x, view_y, half_width, half_height;
    float depth_low, depth_range;
    uint32_t cull, blend;
    uint16_t cut; /* the least alpha that shows, 0 for no cut */
    bool textured, depth_test, depth_write;
    bool reads_alpha; /* blends or cuts out */
    /* The place of a sorted layer in the list, from 1, and 0 for a layer that kept its place. Of
     * two surfaces at one depth the earlier one shows, as if nothing had been sorted. */
    uint8_t number;
} Paint;

/** A corner on the screen. */
typedef struct Corner {
    float x, y;
    float value[VALUES];
} Corner;

/** A triangle on the screen and how its values change. */
typedef struct Triangle {
    Corner from;
    float across[VALUES], down[VALUES];
    float order[CORNERS][2]; /* the places of the corners from the top down */
    uint32_t top, bottom;    /* its rows */
    bool gray;               /* red, green and blue of its light are the same */
} Triangle;

/** Measures the stages of a picture. It reads the clock for a share of the work alone and counts
 * that share for the whole. */
typedef struct StageTimer {
    uint64_t (*now_ns)(void); /* nullptr measures nothing */
    uint64_t last;
    uint32_t turn, scale;
    bool on;
    bool screen; /* all of it counts for the HUD */
    TinyStages stages;
} StageTimer;

/** Starts to measure one piece of work out of every so many. */
static inline void stage_start(StageTimer *timer, uint32_t every) {
    if (timer->now_ns == nullptr)
        return;
    timer->on = timer->turn++ % every == 0;
    timer->scale = every;
    if (timer->on)
        timer->last = timer->now_ns();
}

/** Counts the time since the last call for a stage. */
static inline void stage_end(StageTimer *timer, TinyStage stage) {
    if (!timer->on)
        return;
    const uint64_t now = timer->now_ns();
    const TinyStage counted = timer->screen ? TINY_STAGE_HUD : stage;
    timer->stages.ns[counted] += (now - timer->last) * timer->scale;
    timer->stages.reads[counted] += timer->scale;
    timer->last = now;
}

/**
 * Gives the first pixel whose middle lies at or past an edge.
 * @param edge The place of the edge.
 * @param low The least answer.
 * @param high The largest answer.
 * @return The pixel.
 */
uint32_t Tiny_PixelAt(float edge, uint32_t low, uint32_t high);

/**
 * Draws the rows of a triangle that lie in a band.
 * @param canvas The band.
 * @param paint The state of its batch.
 * @param triangle The triangle.
 * @param first The first row of the band.
 * @param end The row after the last one of the band.
 * @param timer Takes the time of each stage.
 */
void Tiny_RasterTriangle(const Canvas *canvas, const Paint *paint, const Triangle *triangle,
                         uint32_t first, uint32_t end, StageTimer *timer);

#endif
