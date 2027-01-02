/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "soft/soft_setup.h"

#include <math.h>
#include <string.h>

/** True when all corners lie past one side of the view. */
static bool outside(const Point corner[CORNERS]) {
    for (size_t axis = 0; axis < 2u; axis++) {
        size_t low = 0;
        size_t high = 0;
        for (size_t i = 0; i < CORNERS; i++) {
            low += corner[i].clip[axis] < -corner[i].clip[3];
            high += corner[i].clip[axis] > corner[i].clip[3];
        }
        if (low == CORNERS || high == CORNERS)
            return true;
    }
    return false;
}

/** The values a share of the way from some to others. */
static void between(float *out, const float *a, const float *b, size_t count, float share) {
    for (size_t i = 0; i < count; i++)
        out[i] = a[i] + (b[i] - a[i]) * share;
}

/** The point a share of the way from one point to another. */
static Point point_between(const Point *a, const Point *b, float share) {
    Point out;
    between(out.clip, a->clip, b->clip, 4u, share);
    between(out.uv, a->uv, b->uv, 2u, share);
    between(out.color, a->color, b->color, CHANNELS, share);
    between(out.lit, a->lit, b->lit, LIT_VALUES, share);
    return out;
}

/** How far a point lies inside the near plane, a depth of 0, or the far one, a depth of w. */
static float inside_by(const Point *point, bool far) {
    return far ? point->clip[3] - point->clip[2] : point->clip[2];
}

/** Cuts a surface at the near or the far plane in place. Returns how many corners are left. */
static size_t cut_plane(Point corner[CUT_CORNERS], size_t corners, bool far) {
    size_t seen = 0;
    for (size_t i = 0; i < corners; i++)
        seen += inside_by(&corner[i], far) >= 0.0f;
    if (seen == corners)
        return corners;
    Point left[CUT_CORNERS];
    size_t count = 0;
    for (size_t i = 0; i < corners; i++) {
        const Point *a = &corner[i];
        const Point *b = &corner[(i + 1u) % corners];
        const float from = inside_by(a, far);
        const float to = inside_by(b, far);
        if (from >= 0.0f && count < CUT_CORNERS)
            left[count++] = *a;
        if ((from >= 0.0f) != (to >= 0.0f) && count < CUT_CORNERS)
            left[count++] = point_between(a, b, from / (from - to));
    }
    memcpy(corner, left, count * sizeof *corner);
    return count;
}

size_t Soft_CutTriangle(Point corner[CUT_CORNERS]) {
    if (outside(corner))
        return 0;
    const size_t count = cut_plane(corner, CORNERS, false);
    return cut_plane(corner, count, true);
}

bool Soft_ToScreen(const Paint *paint, const Point *point, Corner *out) {
    if (point->clip[3] < LEAST_W)
        return false;
    const float inverse = 1.0f / point->clip[3];
    out->x = paint->view_x + point->clip[0] * inverse * paint->half_width;
    out->y = paint->view_y - point->clip[1] * inverse * paint->half_height;
    out->value[AT_DEPTH] = paint->depth_low + point->clip[2] * inverse * paint->depth_range;
    out->value[AT_INVERSE] = inverse;
    out->value[AT_U] = point->uv[0] * inverse;
    out->value[AT_V] = point->uv[1] * inverse;
    for (size_t i = 0; i < CHANNELS; i++)
        out->value[AT_RED + i] = point->color[i] * inverse;
    for (size_t i = 0; paint->lighting != 0 && i < LIT_VALUES; i++)
        out->lit[i] = point->lit[i] * inverse;
    return true;
}

/** Puts three corners in order from the top down. */
static void sort_down(const Corner *order[CORNERS]) {
    for (size_t pass = 0; pass + 1u < CORNERS; pass++)
        for (size_t i = 0; i + 1u < CORNERS - pass; i++)
            if (order[i + 1u]->y < order[i]->y) {
                const Corner *lower = order[i];
                order[i] = order[i + 1u];
                order[i + 1u] = lower;
            }
}

/** True when the batch hides the side that a triangle of this area shows. A front face has a
 * negative area, since its corners go against the clock and y points down. */
static bool culled(const Paint *paint, float area) {
    if (!isfinite(area) || area == 0.0f)
        return true;
    if (paint->state.cull_mode == R_CULL_NONE)
        return false;
    return (area < 0.0f) == (paint->state.cull_mode == R_CULL_FRONT);
}

/** The ways from the first corner of a triangle to the others, and its area twice. */
typedef struct Sides {
    float ab[2], ac[2], area;
} Sides;

/** Finds how values change for a pixel to the right and for one below. */
static void find_slopes(const Sides *sides, const float *const value[CORNERS], size_t count,
                        float *across, float *down) {
    for (size_t i = 0; i < count; i++) {
        const float to_b = value[1][i] - value[0][i];
        const float to_c = value[2][i] - value[0][i];
        across[i] = (to_b * sides->ac[1] - to_c * sides->ab[1]) / sides->area;
        down[i] = (to_c * sides->ab[0] - to_b * sides->ac[0]) / sides->area;
    }
}

bool Soft_SetTriangle(const Paint *paint, const Corner *const corner[CORNERS], Triangle *out,
                      LitTriangle *face) {
    const Corner *a = corner[0];
    const Corner *b = corner[1];
    const Corner *c = corner[2];
    Sides sides = {.ab = {b->x - a->x, b->y - a->y}, .ac = {c->x - a->x, c->y - a->y}};
    sides.area = sides.ab[0] * sides.ac[1] - sides.ac[0] * sides.ab[1];
    if (culled(paint, sides.area))
        return false;
    *out = (Triangle){.from = {.x = a->x, .y = a->y}};
    memcpy(out->from.value, a->value, sizeof a->value);
    find_slopes(&sides, (const float *const[CORNERS]){a->value, b->value, c->value}, VALUES,
                out->across, out->down);
    if (face != nullptr) {
        memcpy(face->from, a->lit, sizeof a->lit);
        find_slopes(&sides, (const float *const[CORNERS]){a->lit, b->lit, c->lit}, LIT_VALUES,
                    face->across, face->down);
    }
    const Corner *order[CORNERS] = {a, b, c};
    sort_down(order);
    for (size_t i = 0; i < CORNERS; i++) {
        out->order[i][0] = order[i]->x;
        out->order[i][1] = order[i]->y;
    }
    out->top = Soft_PixelAt(order[0]->y, paint->top, paint->bottom);
    out->bottom = Soft_PixelAt(order[2]->y, paint->top, paint->bottom);
    return true;
}
