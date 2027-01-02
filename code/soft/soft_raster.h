/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The inner half of the software picture: it fills the rows of triangles that soft_view.c
 * has placed on the screen. Two bands of rows never write one pixel, so they may run at once. A
 * pixel gets the same color whatever the bands are and whatever order the solid layers come in.
 * soft_raster.c draws the plain states in whole numbers, and soft_shade.c every other one, with the
 * light of soft_light.c.
 */
#ifndef SOFT_RASTER_H
#define SOFT_RASTER_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "soft/soft_image.h"
#include "soft/soft_view.h"

/** What changes over a triangle: the depth, one over w, and the rest divided by w. */
enum { AT_DEPTH, AT_INVERSE, AT_U, AT_V, AT_RED, AT_GREEN, AT_BLUE, AT_ALPHA, VALUES };
/** What changes over a lit triangle besides, divided by w: the place and the normal in the space of
 * the lights, three values each. */
enum { AT_WORLD, AT_NORMAL = 3, LIT_VALUES = 6 };
/** The color channels of a pixel. */
enum { RED, GREEN, BLUE, ALPHA, CHANNELS };
/** The corners of a triangle. */
enum { CORNERS = 3 };
/** The brightest channel. */
enum { BRIGHT = 255 };

/** A w below this lies at the eye. */
static constexpr float LEAST_W = 1e-6f;
/** How much of the enhanced fog is the soft curve, as in code/sys/shaders/fog_depth.glsl. */
static constexpr float SOFT_SHARE = 0.65f;

/** The fog of a pass. The factor grows from 0 at near_at to 1 after a depth of one over scale. Both
 * are in the depth that the canvas stores. */
typedef struct Fog {
    bool on;
    bool soft;      /* the enhanced fog, whose two ends are rounded off */
    bool by_vertex; /* the factor is the alpha of the vertices, and the surface is opaque */
    uint32_t mix;   /* R_FogMix */
    float near_at, scale;
    float tone[CHANNELS];
    uint16_t color[CHANNELS]; /* the same for the plain states, black for R_FOG_MIX_TO_BLACK */
} Fog;

struct Lighting;
struct Kept;
struct SoftKeep;

/** The lights that one word of marks holds a bit for. */
enum { LIGHTS_A_WORD = 32 };

/** How the place and the normal of a lit triangle change, and what its face is as a whole. */
typedef struct LitTriangle {
    float from[LIT_VALUES], across[LIT_VALUES], down[LIT_VALUES]; /* divided by w */
    float edge[2][3]; /* from the first corner to the other two */
    float turn[2][2]; /* how the coordinates of the texture change along them */
    float side[3];    /* the normal of the face, of any length and on either side */
    size_t marks;     /* the first of its words in the marks of its lighting */
    bool reached;     /* a light of the batch reaches it */
} LitTriangle;

/** The rows of one band. The color has the whole picture, and the rest the band alone. */
typedef struct Canvas {
    uint32_t width;
    uint32_t *pixels;
    size_t start; /* the first pixel of the band */
    float *depth;
    uint32_t *owner;                  /* the number of the triangle that set the depth of a pixel */
    const struct Lighting *lightings; /* of the lit batches */
    const LitTriangle *faces;         /* of their triangles */
    struct SoftKeep *keep;            /* the walls that are kept */
} Canvas;

/** Everything that stays the same over a batch. */
typedef struct Paint {
    R_DrawState state;
    const SoftImage *image, *next; /* next shows through by share */
    float share;
    float shift[2]; /* what the coordinates are multiplied by */
    float soft[3];  /* Sys_GpuSoftUniforms, without the last one */
    float brightness;
    uint32_t noise;
    Fog fog;
    uint32_t left, top, right, bottom; /* the pixels that may change */
    float view_x, view_y, half_width, half_height;
    float depth_low, depth_range;
    uint16_t cut; /* the least alpha that shows, 0 for no cut */
    bool plain;   /* soft_raster.c draws it */
    bool smooth, three_point;
    bool hard; /* the edge smoothing holds each pixel at its middle */
    bool textured, depth_test, depth_write;
    bool reads_alpha; /* blends or cuts out */
    /* The layer was sorted. Of two surfaces at one depth the one that the list has first shows
     * then, as if nothing had been sorted. */
    bool sorted;
    bool found; /* Soft_FindTriangle found its pixels that show, before any of them was colored */
    uint32_t lighting; /* the place of its light in the list of the canvas, from 1, 0 for none */
} Paint;

/** A corner on the screen. */
typedef struct Corner {
    float x, y;
    float value[VALUES];
    float lit[LIT_VALUES]; /* of a lit draw alone */
} Corner;

/** The corner that the values of a triangle are counted from. */
typedef struct Origin {
    float x, y;
    float value[VALUES];
} Origin;

/** A triangle on the screen and how its values change. */
typedef struct Triangle {
    Origin from;
    float across[VALUES], down[VALUES];
    float order[CORNERS][2]; /* the places of the corners from the top down */
    uint32_t top, bottom;    /* its rows */
    struct Kept *kept;       /* of a wall that has its light in tiles (soft_keep.h), else nullptr */
    const Paint *whole;      /* of a kept wall, the state that lights it when its tiles do not do */
    bool stirred;            /* a shot or a shadow reaches a part of a kept wall */
    uint32_t number;         /* its place in the list, from 1 */
    uint32_t face;           /* its place in the faces of the canvas, for a lit draw */
    bool gray;               /* red, green and blue of its light are the same */
} Triangle;

/** Pixels of a row, from start to one before end. */
typedef struct Span {
    uint32_t y, start, end;
} Span;

/** Measures the stages of a picture. It reads the clock for a share of the work alone and counts
 * that share for the whole. */
typedef struct StageTimer {
    uint64_t (*now_ns)(void); /* nullptr measures nothing */
    uint64_t last;
    uint32_t turn, scale;
    bool on;
    bool screen; /* all of it counts for the HUD */
    SoftStages stages;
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
static inline void stage_end(StageTimer *timer, SoftStage stage) {
    if (!timer->on)
        return;
    const uint64_t now = timer->now_ns();
    const SoftStage counted = timer->screen ? SOFT_STAGE_HUD : stage;
    timer->stages.ns[counted] += (now - timer->last) * timer->scale;
    timer->stages.reads[counted] += timer->scale;
    timer->last = now;
}

/** How many texels a pixel covers near a place, when a coordinate of one has as many as scale says.
 * w, u and v are those of the place. */
static inline float texels_a_pixel(const Triangle *triangle, const float scale[2],
                                   const float at[3]) {
    const float *across = triangle->across;
    const float *down = triangle->down;
    const float right[2] = {across[AT_U] - at[1] * across[AT_INVERSE],
                            across[AT_V] - at[2] * across[AT_INVERSE]};
    const float below[2] = {down[AT_U] - at[1] * down[AT_INVERSE],
                            down[AT_V] - at[2] * down[AT_INVERSE]};
    return fabsf((right[0] * below[1] - right[1] * below[0]) * scale[0] * scale[1]) * at[0] * at[0];
}

/** How often both sides are halved until a pixel covers about one texel. A surface that leans away
 * takes the level between what it needs along and across. */
static inline uint32_t level_of(float texels, uint32_t levels) {
    enum { FRACTION_BITS = 23, NO_EXPONENT = 127 };
    if (!(texels >= 2.0f))
        return 0;
    uint32_t bits = 0;
    memcpy(&bits, &texels, sizeof bits);
    const uint32_t level = ((bits >> FRACTION_BITS) - NO_EXPONENT + 1u) / 2u;
    return level < levels ? level : levels - 1u;
}

/** The level of an image that has about one texel for a pixel near a place, for a filter that mixes
 * texels. shift is what the coordinates of the triangle are multiplied by. */
static inline const SoftLevel *level_near(const Triangle *triangle, const SoftImage *image,
                                          const float shift[2], const float at[3]) {
    const float scale[2] = {(float)image->level[0].width * shift[0],
                            (float)image->level[0].height * shift[1]};
    return &image->level[level_of(texels_a_pixel(triangle, scale, at), image->levels)];
}

/** Gives the first pixel whose middle lies at or past an edge, from low to high. */
static inline uint32_t Soft_PixelAt(float edge, uint32_t low, uint32_t high) {
    const float pixel = ceilf(edge - 0.5f);
    if (!(pixel > (float)low))
        return low;
    return pixel < (float)high ? (uint32_t)pixel : high;
}

/** Where an edge crosses a height. The corners of an edge come from the top down. */
static inline float Soft_CrossAt(const float a[2], const float b[2], float y) {
    return a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]);
}

/** Gives the two places where the middle of a row crosses the edges of a triangle. */
static inline void Soft_RowEdges(const Triangle *triangle, uint32_t row, float edges[2]) {
    const float *top = triangle->order[0];
    const float *middle = triangle->order[1];
    const float *bottom = triangle->order[2];
    const float height = (float)row + 0.5f;
    edges[0] = Soft_CrossAt(top, bottom, height);
    edges[1] = height < middle[1] ? Soft_CrossAt(top, middle, height)
                                  : Soft_CrossAt(middle, bottom, height);
}

/**
 * Draws the rows of a triangle that lie in a band.
 * @param canvas The band.
 * @param paint The state of its batch.
 * @param triangle The triangle.
 * @param first The first row of the band.
 * @param end The row after the last one of the band.
 * @param timer Takes the time of each stage.
 */
void Soft_RasterTriangle(const Canvas *canvas, const Paint *paint, const Triangle *triangle,
                         uint32_t first, uint32_t end, StageTimer *timer);

/**
 * Finds the pixels of a triangle that show so far, and keeps their depth and its number. No color
 * is made, so a surface that a later one hides costs no light.
 * @param canvas The band.
 * @param paint The state of its batch, which hides what lies behind it at every pixel.
 * @param triangle The triangle.
 * @param first The first row of the band.
 * @param end The row after the last one of the band.
 */
void Soft_FindTriangle(const Canvas *canvas, const Paint *paint, const Triangle *triangle,
                       uint32_t first, uint32_t end);

/**
 * Draws the pixels of a row in any state, as code/sys/shaders/triangle.frag has it.
 * @param canvas The band that holds the row.
 * @param paint The state of the batch.
 * @param triangle The triangle.
 * @param span The pixels.
 */
void Soft_ShadeRow(const Canvas *canvas, const Paint *paint, const Triangle *triangle,
                   const Span *span);

#endif
