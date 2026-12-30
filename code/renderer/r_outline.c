/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_outline.h"

#include <math.h>
#include <string.h>

/** How far apart the places beside a surface lie where the background has to be open, in cells. */
static constexpr float REACH = 2.0f;
/** Cells between the body and the edge of the mask. The outermost ones stay open, since a place off the mask reads them. */
static constexpr float BORDER = 6.0f;
/** The least depth in front of the eye that a corner may have. */
static constexpr float NEAREST = 1.0e-6f;
enum { SAMPLES_A_CELL = 4, SAMPLES = R_OUTLINE_CELLS * SAMPLES_A_CELL };

/** What gives a place its column, its row and its depth, before the divide by depth. */
typedef struct Place {
    float across[4], up[4], depth[4];
} Place;

/** A corner of a triangle in the picture. */
typedef struct Corner {
    float x, y;
} Corner;

/** The samples of a mask, a bit each. */
typedef struct Mask {
    uint64_t lines[SAMPLES][SAMPLES / 64];
} Mask;

/** The box around a body in the picture. */
typedef struct Box {
    Corner low, high;
} Box;

static float dot3(const float a[], const float b[]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

/** How much a row stretches the picture on its axis. A bay off the middle of the view is shifted, and that is no stretch. */
static float stretch(const float row[4], const float depth[4]) {
    const float ahead = dot3(depth, depth), shift = ahead > 0.0f ? dot3(row, depth) / ahead : 0.0f;
    const float own[3] = {row[0] - shift * depth[0], row[1] - shift * depth[1], row[2] - shift * depth[2]};
    return sqrtf(dot3(own, own));
}

/**
 * Finds the corners of a triangle in the picture.
 * @return False when it reaches behind the eye.
 */
static bool corners_find(const Place *place, const R_OutlinePart *part, uint32_t first, Corner out[3]) {
    for (uint32_t k = 0; k < 3u; ++k) {
        const float *at = part->vertices[part->indices[first + k]].position;
        const float depth = dot3(place->depth, at) + place->depth[3];
        if (!(depth > NEAREST))
            return false;
        out[k] = (Corner){(dot3(place->across, at) + place->across[3]) / depth, (dot3(place->up, at) + place->up[3]) / depth};
    }
    return true;
}

/** Finds the box around a body. Its low corner lies past the high one for a body that covers nothing. */
static Box box_find(const Place *place, const R_OutlinePart *parts) {
    Box box = {{INFINITY, INFINITY}, {-INFINITY, -INFINITY}};
    Corner corner[3];
    for (const R_OutlinePart *part = parts; part; part = part->next)
        for (uint32_t i = 0; i + 2u < part->index_count; i += 3u)
            for (int k = 0; k < 3 && corners_find(place, part, i, corner); ++k) {
                box.low = (Corner){fminf(box.low.x, corner[k].x), fminf(box.low.y, corner[k].y)};
                box.high = (Corner){fmaxf(box.high.x, corner[k].x), fmaxf(box.high.y, corner[k].y)};
            }
    return box;
}

/** Marks the samples of a line from one column up to another. */
static void line_fill(uint64_t line[SAMPLES / 64], int from, int to) {
    for (int at = from; at < to;) {
        const int word = at / 64, first = at % 64;
        const int end = to < (word + 1) * 64 ? to - word * 64 : 64;
        const uint64_t below = end == 64 ? UINT64_MAX : (UINT64_C(1) << (unsigned)end) - 1u;
        line[word] |= below & (UINT64_MAX << (unsigned)first);
        at = (word + 1) * 64;
    }
}

/** The first sample whose middle lies at or after a place in cells, inside the mask. */
static int sample_from(float place) {
    const float first = fminf(fmaxf(ceilf(place * (float)SAMPLES_A_CELL - 0.5f), 0.0f), (float)SAMPLES);
    return (int)first;
}

/** Marks the samples whose middle a triangle covers, whichever way round it lies. */
static void triangle_fill(Mask *mask, const Corner corner[3]) {
    const float low = fminf(corner[0].y, fminf(corner[1].y, corner[2].y));
    const float high = fmaxf(corner[0].y, fmaxf(corner[1].y, corner[2].y));
    const int end = sample_from(high);
    for (int line = sample_from(low); line < end; ++line) {
        const float y = ((float)line + 0.5f) / (float)SAMPLES_A_CELL;
        float left = INFINITY, right = -INFINITY;
        for (int i = 0; i < 3; ++i) {
            const Corner a = corner[i], b = corner[(i + 1) % 3];
            if ((a.y <= y) == (b.y <= y))
                continue;
            const float x = a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y);
            left = fminf(left, x);
            right = fmaxf(right, x);
        }
        if (left < right)
            line_fill(mask->lines[line], sample_from(left), sample_from(right));
    }
}

/** The share of a cell that the body covers. */
static float cell_covered(const Mask *mask, int x, int y) {
    static constexpr uint64_t CELL = (UINT64_C(1) << (unsigned)SAMPLES_A_CELL) - 1u;
    const int from = x * SAMPLES_A_CELL;
    int marked = 0;
    for (int line = y * SAMPLES_A_CELL; line < (y + 1) * SAMPLES_A_CELL; ++line)
        marked += __builtin_popcountll(mask->lines[line][from / 64] >> (unsigned)(from % 64) & CELL);
    return (float)marked / (float)(SAMPLES_A_CELL * SAMPLES_A_CELL);
}

/** A quarter of both neighbours and half of the middle, so the edge of the mask shows no steps between the cells. */
static float soften(float before, float middle, float after) { return 0.25f * (before + after) + 0.5f * middle; }

/** Writes the soft coverage of every cell. */
static void cells_write(const Mask *mask, MoTechLightRow *rows) {
    static constexpr int LAST = R_OUTLINE_CELLS - 1;
    float cells[R_OUTLINE_CELLS][R_OUTLINE_CELLS]; /* softened along their line */
    float line[R_OUTLINE_CELLS];
    for (int y = 0; y < R_OUTLINE_CELLS; ++y) {
        for (int x = 0; x < R_OUTLINE_CELLS; ++x)
            line[x] = cell_covered(mask, x, y);
        for (int x = 0; x < R_OUTLINE_CELLS; ++x) {
            const float before = line[x > 0 ? x - 1 : 0];
            const float after = line[x < LAST ? x + 1 : LAST];
            cells[y][x] = soften(before, line[x], after);
        }
    }
    for (int y = 0; y < R_OUTLINE_CELLS; ++y) {
        const float *before = cells[y > 0 ? y - 1 : 0];
        const float *after = cells[y < LAST ? y + 1 : LAST];
        for (int x = 0; x < R_OUTLINE_CELLS; ++x)
            line[x] = soften(before[x], cells[y][x], after[x]);
        memcpy(rows + (size_t)y * ((R_OUTLINE_ROWS - 1) / R_OUTLINE_CELLS), line, sizeof line);
    }
}

/** Fits the mask around a body, with cells as wide as they are high. A body that covers nothing gets a mask of one place. */
static void place_fit(Place *place, const R_OutlinePart *parts) {
    const float wide = stretch(place->across, place->depth), high = stretch(place->up, place->depth);
    const Box box = box_find(place, parts);
    const float width = (box.high.x - box.low.x) / wide, height = (box.high.y - box.low.y) / high;
    const float size = fmaxf(width, height);
    const bool shown = size > 0.0f && isfinite(size);
    const float cells = shown ? ((float)R_OUTLINE_CELLS - 2.0f * BORDER) / size : 0.0f;
    const float columns = shown ? cells / wide : 0.0f;
    const float lines = shown ? cells / high : 0.0f;
    const float half = (float)R_OUTLINE_CELLS * 0.5f;
    const float left = shown ? half - 0.5f * (box.low.x + box.high.x) * columns : half;
    const float below = shown ? half - 0.5f * (box.low.y + box.high.y) * lines : half;
    for (int i = 0; i < 4; ++i) {
        place->across[i] = place->across[i] * columns + place->depth[i] * left;
        place->up[i] = place->up[i] * lines + place->depth[i] * below;
    }
}

void R_OutlineDraw(const float view[16], const R_OutlinePart *parts, MoTechLightRow *rows) {
    Place place;
    for (size_t i = 0; i < 4; ++i) {
        place.across[i] = view[4u * i];
        place.up[i] = view[4u * i + 1u];
        place.depth[i] = view[4u * i + 3u];
    }
    place_fit(&place, parts);
    Mask mask;
    memset(&mask, 0, sizeof mask);
    Corner corner[3];
    for (const R_OutlinePart *part = parts; part; part = part->next)
        for (uint32_t i = 0; i + 2u < part->index_count; i += 3u)
            if (corners_find(&place, part, i, corner))
                triangle_fill(&mask, corner);
    float first[16] = {0};
    static_assert(sizeof first == sizeof *rows, "one row places the mask");
    memcpy(first, &place, sizeof place);
    first[12] = REACH;
    memcpy(rows, first, sizeof first);
    cells_write(&mask, rows + 1);
}
