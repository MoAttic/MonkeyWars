/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The framing of a bust in a bay. See portrait_frame.h. */
#include "portrait_frame.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

#include "motech/status.h"

/* The free room over a head and beside it, as shares of the bay. A bust is measured in one pose, and the head of the liveliest
 * one rises by 7 percent of the bay as it breathes, so the room over it is that and a little more. */
static constexpr float SKY = 0.09f, SIDE = 0.03f;
/* The share of a bust at its lower end that stays under the floor of the bay, since that end is ragged and moves too. */
static constexpr float RIM = 0.04f;
/* The most each side of a head may lose, and the share of a bay that may stay empty before it loses anything, in a bay of the
 * cartridge and in one twice as wide. */
static constexpr float TRIM = 0.15f, TRIM_WIDE = 0.20f, EMPTY = 1.0f / 3.0f, EMPTY_WIDE = 0.12f;
/* The heads a bay of the cartridge is tall, as it frames a fighter of a common build. */
static constexpr float HEADS = 2.4f;
/* The shape of the wider two of the four bays of the cartridge, 35 by 79 cells, and the widest bay the framing moves in on. */
static constexpr float CLASSIC = 35.0f / 79.0f, WIDEST = 2.0f;
/* The least heads a wide bay is tall, however far it moves in on a narrow bust. */
static constexpr float LEAST_HEADS = 1.25f;
/* A bust up to this many times as wide as its bay stands in the middle of it. A wider one is cut at the sides anyway, and there
 * the head stands in the middle. */
static constexpr float FITS = 1.15f;
/* The share of the surface of a bust its head has at least, and how far from the axis its middle is at most, in panels. */
static constexpr float HEAD_SHARE = 0.04f, HEAD_REACH = 1.0f / 3.0f;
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

/** The bust under measure. */
typedef struct Bust {
    const PortraitPoint *points;
    uint32_t count;
    const uint16_t *indices;
    uint32_t index_count;
} Bust;

/** Tells whether a length is finite and over zero. */
static bool above_zero(float length) {
    return isfinite(length) && length > 0.0f;
}

/** Tells whether a shape has a head with a width, over a chin and a floor. */
static bool has_size(const PortraitShape *shape) {
    return shape->width > 0.0f && shape->chin > shape->top && shape->floor > shape->top;
}

/**
 * Tells whether a bust can be read.
 * @param bust The bust.
 * @return True when every point is finite and every index and bone is in range.
 */
static bool readable(const Bust *bust) {
    if (!bust->points || !bust->indices || bust->index_count < 3)
        return false;
    for (uint32_t i = 0; i < bust->count; ++i)
        if (!isfinite(bust->points[i].x) || !isfinite(bust->points[i].y) || bust->points[i].bone >= PORTRAIT_BONES)
            return false;
    for (uint32_t i = 0; i < bust->index_count; ++i)
        if (bust->indices[i] >= bust->count)
            return false;
    return true;
}

/**
 * Sums the surface of each bone and finds the box of its points.
 * @param bust The bust.
 * @param parts Receives a part for each bone.
 * @return The whole surface.
 */
static float sum_parts(const Bust *bust, Part parts[PORTRAIT_BONES]) {
    float whole = 0.0f;
    for (int i = 0; i < PORTRAIT_BONES; ++i)
        parts[i] = (Part){.x0 = INFINITY, .x1 = -INFINITY, .y0 = INFINITY, .y1 = -INFINITY};
    for (uint32_t i = 0; i < bust->count; ++i) {
        const PortraitPoint *point = &bust->points[i];
        Part *part = &parts[point->bone];
        part->x0 = fminf(part->x0, point->x);
        part->x1 = fmaxf(part->x1, point->x);
        part->y0 = fminf(part->y0, point->y);
        part->y1 = fmaxf(part->y1, point->y);
    }
    for (uint32_t i = 0; i + 2 < bust->index_count; i += 3) {
        const PortraitPoint *a = &bust->points[bust->indices[i]], *b = &bust->points[bust->indices[i + 1]],
                            *c = &bust->points[bust->indices[i + 2]];
        const float area = 0.5f * fabsf((b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x));
        Part *part = &parts[a->bone];
        part->area += area;
        part->x += area * (a->x + b->x + c->x) / 3.0f;
        part->y += area * (a->y + b->y + c->y) / 3.0f;
        whole += area;
    }
    for (int i = 0; i < PORTRAIT_BONES; ++i) {
        parts[i].any = parts[i].area > 0.0f;
        if (parts[i].any) {
            parts[i].x /= parts[i].area;
            parts[i].y /= parts[i].area;
        }
    }
    return whole;
}

/**
 * Finds the bone of the head: of those that show enough near the axis, the one that stands highest.
 * @param parts The parts.
 * @param whole The whole surface.
 * @param axis The axis.
 * @param panel The width of the panel.
 * @return The bone, or -1 for none.
 */
static int find_head(const Part parts[PORTRAIT_BONES], float whole, float axis, float panel) {
    int head = -1;
    for (int i = 0; i < PORTRAIT_BONES; ++i) {
        const bool large = parts[i].any && parts[i].area >= HEAD_SHARE * whole;
        const bool central = fabsf(parts[i].x - axis) < HEAD_REACH * panel;
        if (!large || !central)
            continue;
        if (head < 0 || parts[i].y < parts[head].y)
            head = i;
    }
    return head;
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
static bool read_edges(const Bust *bust, float left, float right, float *top, float *floor) {
    float low[COLUMNS];
    int ends = 0;
    float highest = INFINITY;
    for (int column = 0; column < COLUMNS; ++column) {
        const float x = left + (right - left) * (float)column / (float)(COLUMNS - 1);
        float lowest = -INFINITY;
        for (uint32_t i = 0; i + 2 < bust->index_count; i += 3) {
            for (uint32_t side = 0; side < 3; ++side) {
                const PortraitPoint *a = &bust->points[bust->indices[i + side]];
                const PortraitPoint *b = &bust->points[bust->indices[i + (side + 1) % 3]];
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
static void find_sides(const Bust *bust, PortraitShape *shape) {
    const float end = fminf(shape->floor, shape->top + HEADS * (shape->chin - shape->top));
    shape->left = shape->middle - 0.5f * shape->width;
    shape->right = shape->middle + 0.5f * shape->width;
    for (uint32_t i = 0; i < bust->count; ++i) {
        if (bust->points[i].y <= end) {
            shape->left = fminf(shape->left, bust->points[i].x);
            shape->right = fmaxf(shape->right, bust->points[i].x);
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
static bool take_band(const Bust *bust, float axis, float panel, PortraitShape *shape) {
    float left = INFINITY, right = -INFINITY;
    if (!read_edges(bust, axis - HEAD_REACH * panel, axis + HEAD_REACH * panel, &shape->top, &shape->floor))
        return false;
    shape->chin = shape->top + BAND * (shape->floor - shape->top);
    for (uint32_t i = 0; i < bust->count; ++i) {
        const PortraitPoint *point = &bust->points[i];
        if (point->y > shape->chin || fabsf(point->x - axis) >= BAND_REACH * panel)
            continue;
        left = fminf(left, point->x);
        right = fmaxf(right, point->x);
    }
    shape->middle = 0.5f * (left + right);
    shape->width = right - left;
    return shape->width > 0.0f;
}

int Portrait_Measure(const PortraitPoint *points, uint32_t count, const uint16_t *indices, uint32_t index_count, float axis,
                     float panel, PortraitShape *out) {
    const Bust bust = {points, count, indices, index_count};
    const bool bay = isfinite(axis) && above_zero(panel);
    if (!out || !bay || !readable(&bust))
        return MOTECH_ERR_INVALID;
    Part parts[PORTRAIT_BONES];
    const float whole = sum_parts(&bust, parts);
    const int head = find_head(parts, whole, axis, panel);
    if (head < 0)
        return MOTECH_ERR_NOT_FOUND;
    float left = INFINITY, right = -INFINITY;
    PortraitShape shape = {.top = INFINITY, .chin = parts[head].y1, .bone = (uint32_t)head};
    for (int i = 0; i < PORTRAIT_BONES; ++i) {
        if (i != head && !sits_on(&parts[i], &parts[head]))
            continue;
        left = fminf(left, parts[i].x0);
        right = fmaxf(right, parts[i].x1);
        shape.top = fminf(shape.top, parts[i].y0);
    }
    shape.middle = 0.5f * (left + right);
    shape.width = right - left;
    float edge = 0.0f;
    const bool stands = read_edges(&bust, shape.middle - 0.25f * shape.width, shape.middle + 0.25f * shape.width, &edge, &shape.floor);
    const bool headless = !stands || shape.top - edge > OVER * (shape.floor - edge);
    if (headless && !take_band(&bust, axis, panel, &shape))
        return MOTECH_ERR_NOT_FOUND;
    if (!has_size(&shape))
        return MOTECH_ERR_NOT_FOUND;
    find_sides(&bust, &shape);
    *out = shape;
    return MOTECH_OK;
}

int Portrait_BoneMiddle(const PortraitPoint *points, uint32_t count, uint32_t bone, float *out) {
    if (!points || !out)
        return MOTECH_ERR_INVALID;
    float left = INFINITY, right = -INFINITY;
    for (uint32_t i = 0; i < count; ++i) {
        if (points[i].bone != bone)
            continue;
        if (!isfinite(points[i].x))
            return MOTECH_ERR_INVALID;
        left = fminf(left, points[i].x);
        right = fmaxf(right, points[i].x);
    }
    if (left > right)
        return MOTECH_ERR_NOT_FOUND;
    *out = 0.5f * (left + right);
    return MOTECH_OK;
}

float Portrait_Closer(float aspect) {
    return sqrtf(fminf(fmaxf(aspect / CLASSIC, 1.0f), WIDEST));
}

int Portrait_Place(const PortraitShape *shape, float aspect, PortraitFrame *out) {
    if (!shape || !out)
        return MOTECH_ERR_INVALID;
    const float lines[] = {shape->top, shape->chin, shape->floor, shape->middle, shape->width, shape->left, shape->right};
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i)
        if (!isfinite(lines[i]))
            return MOTECH_ERR_INVALID;
    if (!above_zero(aspect) || !has_size(shape))
        return MOTECH_ERR_INVALID;
    const float body = (1.0f - RIM) * (shape->floor - shape->top);
    const float open = fminf(fmaxf(aspect / CLASSIC, 1.0f), WIDEST) - 1.0f; /* 0 for a bay of the cartridge, 1 for a wide one */
    const float trim = TRIM + open * (TRIM_WIDE - TRIM), bare = EMPTY + open * (EMPTY_WIDE - EMPTY);
    /* as tall as its heads, or less for a bust that ends sooner */
    const float tall = fminf(body / (1.0f - SKY), HEADS / Portrait_Closer(aspect) * (shape->chin - shape->top));
    /* as wide as the whole head, or less where that would leave too much of the bay empty */
    const float whole = shape->width / (1.0f - 2.0f * SIDE) / aspect;
    const float least = fmaxf((1.0f - 2.0f * trim) * shape->width / aspect, body / (1.0f - bare));
    float height = fmaxf(tall, fminf(whole, least));
    /* a wide bay moves in on a bust that ends before its sides, as far as the whole head stays in it */
    if (shape->right > shape->left) {
        const float sides = fmaxf((shape->right - shape->left) / aspect, LEAST_HEADS * (shape->chin - shape->top));
        height += open * (fminf(height, fmaxf(sides, whole)) - height);
    }
    /* the floor of the bay is over the end of the bust, never under it */
    const float bottom = shape->top + fminf(body, (1.0f - SKY) * height);
    /* A head so wide that the bay stands emptier than allowed even with its sides cut rises from the floor to the middle as the
     * bay narrows. On the floor it would lie at the foot of a black bay. */
    const float empty = 1.0f - body / height;
    const float lift = fmaxf(fminf(empty - EMPTY, 0.5f * empty), 0.0f) * height;
    float middle = shape->middle;
    const float across = height * aspect;
    if (shape->right > shape->left && shape->right - shape->left <= FITS * across) {
        /* on the middle of the bust, as far as the whole head stays inside */
        const float room = fmaxf(0.5f * (across - shape->width) - SIDE * across, 0.0f);
        middle += fminf(fmaxf(0.5f * (shape->left + shape->right) - middle, -room), room);
    }
    *out = (PortraitFrame){.x = middle, .y = bottom - 0.5f * height + lift, .height = height};
    return MOTECH_OK;
}
