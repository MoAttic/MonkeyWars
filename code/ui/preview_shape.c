/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The measure of a bust. See preview_shape.h. */
#include "preview_shape.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

#include "motech/status.h"

/* The share of the surface of a bust its head has at least, and how far from the axis its middle is at most, in panels. */
static constexpr float HEAD_SHARE = 0.04f, HEAD_REACH = 1.0f / 3.0f;
/* A lower bay tilts its fighter, so long legs stand in the picture too, and the head of the Mantid Drone falls to 3.4 percent of
 * it. A part wider than these panels is a torso where a part with this smaller share stands before it. */
static constexpr float SMALL_SHARE = 0.03f, TORSO_WIDTH = 1.75f;
/* A bust that stands higher than its head by this share of its own height has no head of its own. Then this upper share of it
 * counts as the head, as far to the sides as these panels. */
static constexpr float OVER = 0.1f, BAND = 0.38f, BAND_REACH = 1.2f;
/* The columns the edges of a bust are read in, and the share of them that may end over its floor. */
enum { COLUMNS = 33 };
static constexpr float FLOOR_SHARE = 0.25f;

/** The surface one bone shows and the box of its points. */
typedef struct Part {
    float area, x, y; /* the surface, and its middle weighted by it until all is summed */
    float x0, x1, y0, y1;
    bool any;
} Part;

/** Tells whether a length is finite and over zero. */
static bool above_zero(float length) {
    return isfinite(length) && length > 0.0f;
}

bool PreviewShape_HasSize(const PreviewShape *shape) {
    const bool stands = shape->chin > shape->top && shape->floor > shape->top;
    return stands && shape->width > 0.0f;
}

/** Gives the point at a corner of a triangle. Points are read this way alone, so one no triangle uses counts for nothing. */
static const PreviewPoint *corner(const PreviewMesh *bust, uint32_t index) {
    return &bust->points[bust->indices[index]];
}

/**
 * Tells whether a bust can be read.
 * @param bust The bust.
 * @return True when every index is in range, and every point a triangle uses is finite and has its bone in range.
 */
static bool readable(const PreviewMesh *bust) {
    if (!bust->points || !bust->indices || bust->index_count < 3)
        return false;
    for (uint32_t i = 0; i < bust->index_count; ++i) {
        if (bust->indices[i] >= bust->count)
            return false;
        const PreviewPoint *point = corner(bust, i);
        if (!isfinite(point->x) || !isfinite(point->y) || point->bone >= PREVIEW_BONES)
            return false;
    }
    return true;
}

/**
 * Sums the surface of each bone and finds the box of its points.
 * @param bust The bust.
 * @param parts Receives a part for each bone.
 * @return The whole surface.
 */
static float sum_parts(const PreviewMesh *bust, Part parts[PREVIEW_BONES]) {
    float whole = 0.0f;
    for (int i = 0; i < PREVIEW_BONES; ++i)
        parts[i] = (Part){.x0 = INFINITY, .x1 = -INFINITY, .y0 = INFINITY, .y1 = -INFINITY};
    for (uint32_t i = 0; i < bust->index_count; ++i) {
        const PreviewPoint *point = corner(bust, i);
        Part *part = &parts[point->bone];
        part->x0 = fminf(part->x0, point->x);
        part->x1 = fmaxf(part->x1, point->x);
        part->y0 = fminf(part->y0, point->y);
        part->y1 = fmaxf(part->y1, point->y);
    }
    for (uint32_t i = 0; i + 2 < bust->index_count; i += 3) {
        const PreviewPoint *a = corner(bust, i), *b = corner(bust, i + 1), *c = corner(bust, i + 2);
        const float area = 0.5f * fabsf((b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x));
        Part *part = &parts[a->bone];
        part->area += area;
        part->x += area * (a->x + b->x + c->x) / 3.0f;
        part->y += area * (a->y + b->y + c->y) / 3.0f;
        whole += area;
    }
    for (int i = 0; i < PREVIEW_BONES; ++i) {
        parts[i].any = parts[i].area > 0.0f;
        if (parts[i].any) {
            parts[i].x /= parts[i].area;
            parts[i].y /= parts[i].area;
        }
    }
    return whole;
}

/**
 * Finds the highest part near the axis of those that show enough.
 * @param parts The parts.
 * @param least The least surface.
 * @param axis The axis.
 * @param panel The width of the panel.
 * @return The bone, or -1 for none.
 */
static int find_highest(const Part parts[PREVIEW_BONES], float least, float axis, float panel) {
    int head = -1;
    for (int i = 0; i < PREVIEW_BONES; ++i) {
        const bool large = parts[i].any && parts[i].area >= least;
        const bool central = fabsf(parts[i].x - axis) < HEAD_REACH * panel;
        if (!large || !central)
            continue;
        if (head < 0 || parts[i].y < parts[head].y)
            head = i;
    }
    return head;
}

/**
 * Finds the bone of the head. A small one counts only before a torso, so an eye or a jaw never takes the place of a head.
 * @param parts The parts.
 * @param whole The whole surface.
 * @param axis The axis.
 * @param panel The width of the panel.
 * @return The bone, or -1 for none.
 */
static int find_head(const Part parts[PREVIEW_BONES], float whole, float axis, float panel) {
    const int head = find_highest(parts, HEAD_SHARE * whole, axis, panel);
    if (head < 0 || parts[head].x1 - parts[head].x0 <= TORSO_WIDTH * panel)
        return head;
    return find_highest(parts, SMALL_SHARE * whole, axis, panel);
}

/**
 * Tells whether a part sits on the head, as a jaw, an eye, a horn or a crest does.
 * @param part The part.
 * @param head The head.
 * @return True when its middle is over the box of the head and it is not larger than the head.
 */
static bool sits_on(const Part *part, const Part *head) {
    const bool smaller = part->any && part->area <= head->area;
    const bool across = part->x >= head->x0 && part->x <= head->x1;
    const bool down = part->y <= head->y1 && part->y >= head->y0 - 0.5f * (head->y1 - head->y0);
    return smaller && across && down;
}

/** Orders two floats for qsort. */
static int by_value(const void *a, const void *b) {
    const float x = *(const float *)a, y = *(const float *)b;
    return (x > y) - (x < y);
}

/**
 * Reads the upper and the lower edge of a bust between two lines.
 * @param bust The bust.
 * @param left The left line.
 * @param right The right line.
 * @param top Receives the highest point of the upper edge.
 * @param floor Receives the height of the lower edge that FLOOR_SHARE of its columns end over.
 * @return False when the bust covers no column there.
 */
static bool read_edges(const PreviewMesh *bust, float left, float right, float *top, float *floor) {
    float low[COLUMNS];
    int ends = 0;
    float highest = INFINITY;
    for (int column = 0; column < COLUMNS; ++column) {
        const float x = left + (right - left) * (float)column / (float)(COLUMNS - 1);
        float lowest = -INFINITY;
        for (uint32_t i = 0; i + 2 < bust->index_count; i += 3) {
            for (uint32_t side = 0; side < 3; ++side) {
                const PreviewPoint *a = corner(bust, i + side);
                const PreviewPoint *b = corner(bust, i + (side + 1) % 3);
                const float span = b->x - a->x;
                const float along = span != 0.0f ? (x - a->x) / span : -1.0f;
                if (!(along >= 0.0f) || !(along <= 1.0f))
                    continue;
                const float y = a->y + along * (b->y - a->y);
                lowest = fmaxf(lowest, y);
                highest = fminf(highest, y);
            }
        }
        if (isfinite(lowest))
            low[ends++] = lowest;
    }
    if (ends == 0)
        return false;
    qsort(low, (size_t)ends, sizeof low[0], by_value);
    const float at = FLOOR_SHARE * (float)(ends - 1);
    const int under = (int)at;
    const int over = under + 1 < ends ? under + 1 : under;
    *top = highest;
    *floor = low[under] + (at - (float)under) * (low[over] - low[under]);
    return true;
}

/**
 * Finds the sides of a bust as far down as a bay shows it.
 * @param bust The bust.
 * @param shape The shape, whose sides it writes.
 */
static void find_sides(const PreviewMesh *bust, PreviewShape *shape) {
    const float end = fminf(shape->floor, shape->top + PREVIEW_HEADS * (shape->chin - shape->top));
    shape->left = shape->middle - 0.5f * shape->width;
    shape->right = shape->middle + 0.5f * shape->width;
    for (uint32_t i = 0; i < bust->index_count; ++i) {
        const PreviewPoint *point = corner(bust, i);
        if (point->y <= end) {
            shape->left = fminf(shape->left, point->x);
            shape->right = fmaxf(shape->right, point->x);
        }
    }
}

/**
 * Takes the upper part of a bust for its head.
 * @param bust The bust.
 * @param axis The axis.
 * @param panel The width of the panel.
 * @param shape Receives the shape.
 * @return False when nothing of the bust is there.
 */
static bool take_band(const PreviewMesh *bust, float axis, float panel, PreviewShape *shape) {
    float left = INFINITY, right = -INFINITY;
    if (!read_edges(bust, axis - HEAD_REACH * panel, axis + HEAD_REACH * panel, &shape->top, &shape->floor))
        return false;
    shape->chin = shape->top + BAND * (shape->floor - shape->top);
    for (uint32_t i = 0; i < bust->index_count; ++i) {
        const PreviewPoint *point = corner(bust, i);
        if (point->y > shape->chin || fabsf(point->x - axis) >= BAND_REACH * panel)
            continue;
        left = fminf(left, point->x);
        right = fmaxf(right, point->x);
    }
    shape->middle = 0.5f * (left + right);
    shape->width = right - left;
    return shape->width > 0.0f;
}

int PreviewShape_Measure(const PreviewMesh *bust, float axis, float panel, PreviewShape *out) {
    const bool bay = isfinite(axis) && above_zero(panel);
    if (!bust || !out || !bay)
        return MOTECH_ERR_INVALID;
    if (!readable(bust))
        return MOTECH_ERR_INVALID;
    Part parts[PREVIEW_BONES];
    const float whole = sum_parts(bust, parts);
    const int head = find_head(parts, whole, axis, panel);
    if (head < 0)
        return MOTECH_ERR_NOT_FOUND;
    float left = INFINITY, right = -INFINITY;
    PreviewShape shape = {.top = INFINITY, .chin = parts[head].y1};
    for (int i = 0; i < PREVIEW_BONES; ++i) {
        if (i != head && !sits_on(&parts[i], &parts[head]))
            continue;
        left = fminf(left, parts[i].x0);
        right = fmaxf(right, parts[i].x1);
        shape.top = fminf(shape.top, parts[i].y0);
    }
    shape.middle = 0.5f * (left + right);
    shape.width = right - left;
    float edge = 0.0f;
    const bool stands = read_edges(bust, shape.middle - 0.25f * shape.width, shape.middle + 0.25f * shape.width, &edge, &shape.floor);
    const bool headless = !stands || shape.top - edge > OVER * (shape.floor - edge);
    if (headless && !take_band(bust, axis, panel, &shape))
        return MOTECH_ERR_NOT_FOUND;
    if (!PreviewShape_HasSize(&shape))
        return MOTECH_ERR_NOT_FOUND;
    find_sides(bust, &shape);
    *out = shape;
    return MOTECH_OK;
}

int PreviewShape_MeasureWhole(const PreviewMesh *bust, PreviewShape *out) {
    if (!bust || !out || !readable(bust))
        return MOTECH_ERR_INVALID;
    float x0 = INFINITY, x1 = -INFINITY, y0 = INFINITY, y1 = -INFINITY;
    for (uint32_t i = 0; i < bust->index_count; ++i) {
        const PreviewPoint *point = corner(bust, i);
        x0 = fminf(x0, point->x);
        x1 = fmaxf(x1, point->x);
        y0 = fminf(y0, point->y);
        y1 = fmaxf(y1, point->y);
    }
    const PreviewShape shape = {.top = y0,
                                .chin = y1,
                                .floor = y1,
                                .middle = 0.5f * (x0 + x1),
                                .width = x1 - x0,
                                .left = x0,
                                .right = x1};
    if (!PreviewShape_HasSize(&shape))
        return MOTECH_ERR_NOT_FOUND;
    *out = shape;
    return MOTECH_OK;
}
