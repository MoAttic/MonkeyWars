/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_plan.c
 * @brief Rasterises the floors of a solid mesh from above. The highest floor over a pixel wins.
 */
#include "assets/pack_plan.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { PLAN_PIXELS = PACK_PLAN_SIDE * PACK_PLAN_SIDE, PLAN_MARGIN = 4, PLAN_DARK = 70 };

/** The slope threshold of the game's mesh trace. */
static constexpr float PLAN_FLOOR_Y = 0.7f;

/** What one pixel shows. */
typedef struct PlanDot {
    float height;
    bool floor, water;
} PlanDot;

/**
 * Tells whether a triangle is drawn: solid or water, and facing up, counter clockwise seen from above.
 * @param file The arena.
 * @param t The triangle.
 * @param v Receives its corners.
 * @return true for a floor.
 */
static bool floor_of(const Pack_ArenaFile *file, uint32_t t, const float *v[3]) {
    const Pack_CollisionMesh *mesh = &file->solid;
    const Pack_Surface *surface = &file->surfaces[mesh->surface[t]];
    for (int k = 0; k < 3; k++) {
        v[k] = mesh->verts[mesh->tris[t][k]];
    }
    const float ax = v[1][0] - v[0][0], ay = v[1][1] - v[0][1], az = v[1][2] - v[0][2];
    const float bx = v[2][0] - v[0][0], by = v[2][1] - v[0][1], bz = v[2][2] - v[0][2];
    const float x = ay * bz - az * by, y = az * bx - ax * bz, z = ax * by - ay * bx;
    const bool shown = surface->solid || surface->wet;
    return shown && y > 0.0f && y >= PLAN_FLOOR_Y * sqrtf(x * x + y * y + z * z);
}

/**
 * Paints one floor triangle where it is the highest.
 * @param dots The picture.
 * @param p Its corners: x and y in pixels, then the height in metres.
 * @param surface Its surface.
 */
static void paint(PlanDot *dots, float p[3][3], const Pack_Surface *surface) {
    const float area = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]);
    const int x0 = (int)(fminf(p[0][0], fminf(p[1][0], p[2][0]))), x1 = (int)(fmaxf(p[0][0], fmaxf(p[1][0], p[2][0])));
    const int y0 = (int)(fminf(p[0][1], fminf(p[1][1], p[2][1]))), y1 = (int)(fmaxf(p[0][1], fmaxf(p[1][1], p[2][1])));
    for (int y = y0; y <= y1 && y < PACK_PLAN_SIDE; y++) {
        for (int x = x0; x <= x1 && x < PACK_PLAN_SIDE; x++) {
            float share[3];
            const float at_x = (float)x + 0.5f, at_y = (float)y + 0.5f;
            for (int k = 0; k < 3; k++) {
                const float *a = p[(k + 1) % 3], *b = p[(k + 2) % 3];
                share[k] = ((a[0] - at_x) * (b[1] - at_y) - (b[0] - at_x) * (a[1] - at_y)) / area;
            }
            if (share[0] < 0.0f || share[1] < 0.0f || share[2] < 0.0f) {
                continue;
            }
            float height = share[0] * p[0][2] + share[1] * p[1][2] + share[2] * p[2][2];
            const bool water = surface->wet && surface->water_y >= height;
            height = water ? surface->water_y : height;
            PlanDot *dot = &dots[y * PACK_PLAN_SIDE + x];
            if (!dot->floor || height > dot->height) {
                *dot = (PlanDot){height, true, water};
            }
        }
    }
}

/**
 * Colours the picture: each floor lighter the higher it is, water blue.
 * @param dots The picture.
 * @param rgba Receives the pixels, already cleared.
 * @param bottom Height of the lowest floor.
 * @param rise Height of the highest floor above it.
 */
static void shade(const PlanDot *dots, uint8_t *rgba, float bottom, float rise) {
    for (int i = 0; i < PLAN_PIXELS; i++) {
        if (!dots[i].floor) {
            continue;
        }
        const float share = rise > 0.0f ? fminf(fmaxf((dots[i].height - bottom) / rise, 0.0f), 1.0f) : 1.0f;
        const uint8_t light = (uint8_t)((float)PLAN_DARK + share * (float)(255 - PLAN_DARK));
        uint8_t *px = rgba + (size_t)i * 4;
        px[0] = dots[i].water ? light / 4 : light;
        px[1] = dots[i].water ? light / 2 : light;
        px[2] = dots[i].water ? 255 : light;
        px[3] = 255;
    }
}

int Pack_PlanDraw(const Pack_ArenaFile *file, uint8_t *rgba, size_t size) {
    if (!file || !rgba || size < (size_t)4 * PLAN_PIXELS) {
        return MOTECH_ERR_INVALID;
    }
    PlanDot *dots = calloc(PLAN_PIXELS, sizeof *dots);
    if (!dots) {
        return MOTECH_ERR_NOMEM;
    }
    float low[3] = {INFINITY, INFINITY, INFINITY}, high[3] = {-INFINITY, -INFINITY, -INFINITY};
    const float *v[3];
    for (uint32_t t = 0; t < file->solid.tri_count; t++) {
        for (int k = 0; floor_of(file, t, v) && k < 9; k++) {
            low[k % 3] = fminf(low[k % 3], v[k / 3][k % 3]);
            high[k % 3] = fmaxf(high[k % 3], v[k / 3][k % 3]);
        }
    }
    const float wide = high[0] - low[0], deep = high[2] - low[2];
    const float scale = (PACK_PLAN_SIDE - 2 * PLAN_MARGIN) / fmaxf(wide, deep);
    const float left = ((float)PACK_PLAN_SIDE - wide * scale) * 0.5f, top = ((float)PACK_PLAN_SIDE - deep * scale) * 0.5f;
    for (uint32_t t = 0; t < file->solid.tri_count; t++) {
        if (!floor_of(file, t, v)) {
            continue;
        }
        float p[3][3];
        for (int k = 0; k < 3; k++) {
            p[k][0] = left + (v[k][0] - low[0]) * scale;
            p[k][1] = top + (v[k][2] - low[2]) * scale;
            p[k][2] = v[k][1];
        }
        paint(dots, p, &file->surfaces[file->solid.surface[t]]);
    }
    memset(rgba, 0, (size_t)4 * PLAN_PIXELS);
    shade(dots, rgba, low[1], high[1] - low[1]);
    free(dots);
    return MOTECH_OK;
}
