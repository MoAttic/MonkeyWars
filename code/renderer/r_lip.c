/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Finds where the shells of a moving model end beside each other, see r_lip.h. */
#include "renderer/r_lip.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* The ways of the rims at one corner cancel out below this length, and the lip then ends in the corner itself. */
static constexpr float PUSH_LEAST = 0.3f;

/** A vertex by the bone it hangs on and the place it has there. */
typedef struct Corner {
    float position[3];
    uint32_t bone;
    uint32_t vertex;
} Corner;

/** One side of a face, between two points in rising order. */
typedef struct Side {
    uint32_t low, high;
    uint32_t face; /* the index its face begins at */
    uint32_t turn; /* which corner of the face it begins at */
} Side;

/** The work of one search. A point is all vertices of one bone at one place. */
typedef struct Search {
    const Pack_Model *model;
    Corner *corners;
    uint32_t *bone;  /* of each vertex */
    uint32_t *point; /* of each vertex */
    uint32_t *shell; /* of each point, the way to the point that names its shell */
    Side *sides;
    size_t side_count, side_room;
    float (*sum)[3]; /* of each point, the summed ways off its rims */
} Search;

/**
 * Orders corners by bone, then by place, bit for bit.
 * @param left Corner.
 * @param right Corner.
 * @return Below, at or above 0.
 */
static int corner_order(const void *left, const void *right) {
    const Corner *a = left, *b = right;
    if (a->bone != b->bone)
        return a->bone < b->bone ? -1 : 1;
    return memcmp((const unsigned char *)a->position, (const unsigned char *)b->position, sizeof a->position);
}

/**
 * Orders sides by their two points.
 * @param left Side.
 * @param right Side.
 * @return Below, at or above 0.
 */
static int side_order(const void *left, const void *right) {
    const Side *a = left, *b = right;
    if (a->low != b->low)
        return a->low < b->low ? -1 : 1;
    if (a->high != b->high)
        return a->high < b->high ? -1 : 1;
    return 0;
}

/**
 * Gives every vertex its bone and its point.
 * @param s Search to fill.
 */
static void points_find(Search *s) {
    const Pack_Model *model = s->model;
    for (uint32_t p = 0; p < model->part_count; ++p) {
        const Pack_ModelPart *part = &model->parts[p];
        for (uint32_t i = 0; i < part->index_count; ++i)
            s->bone[model->indices[part->first_index + i]] = part->bone;
    }
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        if (model->vertex_bones)
            s->bone[v] = model->vertex_bones[v];
        s->corners[v] = (Corner){.bone = s->bone[v], .vertex = v};
        /* Adding zero turns -0 into +0, so both sides of an axis compare equal. */
        for (int axis = 0; axis < 3; ++axis)
            s->corners[v].position[axis] = model->vertices[v].position[axis] + 0.0f;
    }
    qsort(s->corners, model->vertex_count, sizeof *s->corners, corner_order);
    uint32_t point = 0;
    for (uint32_t i = 0; i < model->vertex_count; ++i) {
        if (i > 0 && corner_order(&s->corners[i - 1u], &s->corners[i]) != 0)
            ++point;
        s->point[s->corners[i].vertex] = point;
    }
    for (uint32_t i = 0; i < model->vertex_count; ++i)
        s->shell[i] = i;
}

/**
 * Finds the point that names the shell of a point, and shortens the way there.
 * @param s Search.
 * @param point Point.
 * @return The naming point.
 */
static uint32_t shell_of(Search *s, uint32_t point) {
    while (s->shell[point] != point) {
        s->shell[point] = s->shell[s->shell[point]];
        point = s->shell[point];
    }
    return point;
}

/**
 * Lists the sides of a face with an area and joins its points into one shell.
 * @param s Search.
 * @param face Index its corners begin at.
 */
static void face_sides(Search *s, uint32_t face) {
    const uint16_t *corners = &s->model->indices[face];
    const uint32_t at[3] = {s->point[corners[0]], s->point[corners[1]], s->point[corners[2]]};
    if (at[0] == at[1] || at[1] == at[2] || at[2] == at[0])
        return;
    for (uint32_t k = 0; k < 3u && s->side_count < s->side_room; ++k) {
        Side side = {.low = at[k], .high = at[(k + 1u) % 3u], .face = face, .turn = k};
        s->shell[shell_of(s, side.low)] = shell_of(s, side.high);
        if (side.low > side.high) {
            side.low = side.high;
            side.high = at[k];
        }
        s->sides[s->side_count++] = side;
    }
}

/**
 * Lists the sides of every face with an area and joins the faces that share a point into shells.
 * @param s Search to fill.
 * @return True when the faces form more than one shell.
 */
static bool sides_find(Search *s) {
    const Pack_Model *model = s->model;
    for (uint32_t p = 0; p < model->part_count; ++p) {
        const Pack_ModelPart *part = &model->parts[p];
        for (uint32_t i = 0; i < part->index_count; i += 3u)
            face_sides(s, part->first_index + i);
    }
    qsort(s->sides, s->side_count, sizeof *s->sides, side_order);
    for (size_t i = 1; i < s->side_count; ++i)
        if (shell_of(s, s->sides[i].low) != shell_of(s, s->sides[0].low))
            return true;
    return false;
}

/**
 * Finds the way off a rim: in the plane of its face, square to the rim and away from the third corner.
 * @param a Rim corner.
 * @param b Rim corner.
 * @param c Third corner of the face.
 * @param out Receives the unit way.
 * @return False for a face with no area.
 */
static bool way_off(const float a[3], const float b[3], const float c[3], float out[3]) {
    float along = 0.0f, length = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        along += (b[axis] - a[axis]) * (c[axis] - a[axis]);
        length += (b[axis] - a[axis]) * (b[axis] - a[axis]);
    }
    if (!(length > 0.0f))
        return false;
    float size = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        out[axis] = (b[axis] - a[axis]) * (along / length) - (c[axis] - a[axis]);
        size += out[axis] * out[axis];
    }
    size = sqrtf(size);
    if (!(size > 0.0f) || !isfinite(size))
        return false;
    for (int axis = 0; axis < 3; ++axis)
        out[axis] /= size;
    return true;
}

/**
 * Measures how far a point lies from a line between two ends.
 * @param p Point.
 * @param a End of the line.
 * @param b Other end, not at the first.
 * @return The distance.
 */
static float off_line(const float p[3], const float a[3], const float b[3]) {
    float along = 0.0f, length = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        along += (p[axis] - a[axis]) * (b[axis] - a[axis]);
        length += (b[axis] - a[axis]) * (b[axis] - a[axis]);
    }
    const float share = fminf(fmaxf(along / length, 0.0f), 1.0f);
    float square = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        const float off = p[axis] - a[axis] - (b[axis] - a[axis]) * share;
        square += off * off;
    }
    return sqrtf(square);
}

/**
 * Tells whether two rims run along each other: over some stretch, and not at one point alone, neither leaves the other.
 * @param rim Ends of a rim.
 * @param other Ends of a rim of another shell.
 * @param reach How far apart they may be.
 * @return True when they do.
 */
static bool rims_meet(const float *const rim[2], const float *const other[2], float reach) {
    float share[2] = {0.0f, 0.0f}, length = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        const float along = rim[1][axis] - rim[0][axis];
        length += along * along;
        for (int k = 0; k < 2; ++k)
            share[k] += (other[k][axis] - rim[0][axis]) * along;
    }
    const float from = fmaxf(fminf(share[0], share[1]) / length, 0.0f);
    const float to = fminf(fmaxf(share[0], share[1]) / length, 1.0f);
    if ((to - from) * sqrtf(length) <= reach)
        return false;
    float start[3], end[3];
    for (int axis = 0; axis < 3; ++axis) {
        start[axis] = rim[0][axis] + (rim[1][axis] - rim[0][axis]) * from;
        end[axis] = rim[0][axis] + (rim[1][axis] - rim[0][axis]) * to;
    }
    return off_line(start, other[0], other[1]) <= reach && off_line(end, other[0], other[1]) <= reach;
}

/**
 * Finds the ends of a side.
 * @param s Search.
 * @param side The side.
 * @param ends Receives the places of its two corners.
 */
static void side_ends(const Search *s, const Side *side, const float *ends[2]) {
    const uint16_t *face = &s->model->indices[side->face];
    for (uint32_t k = 0; k < 2u; ++k)
        ends[k] = s->model->vertices[face[(side->turn + k) % 3u]].position;
}

/**
 * Tells whether a rim of another shell runs along a rim.
 * @param s Search whose sides are the rims alone.
 * @param side The rim.
 * @param reach How far apart they may be.
 * @return True when one does.
 */
static bool rim_joins(Search *s, const Side *side, float reach) {
    const uint32_t own = shell_of(s, side->low);
    const float *ends[2], *other[2];
    side_ends(s, side, ends);
    for (size_t i = 0; i < s->side_count; ++i) {
        if (shell_of(s, s->sides[i].low) == own)
            continue;
        side_ends(s, &s->sides[i], other);
        if (rims_meet(ends, other, reach))
            return true;
    }
    return false;
}

/**
 * Keeps the sides only one face has.
 * @param s Search with its sides in order.
 */
static void rims_keep(Search *s) {
    size_t kept = 0;
    for (size_t i = 0, end = 0; i < s->side_count; i = end) {
        for (end = i + 1u; end < s->side_count && side_order(&s->sides[i], &s->sides[end]) == 0; ++end) {
        }
        if (end == i + 1u)
            s->sides[kept++] = s->sides[i];
    }
    s->side_count = kept;
}

/**
 * Marks a rim that gets a lip and adds its way to both of its points. A face that spans bones has no plane of its own, so its
 * sides are none.
 * @param s Search.
 * @param side The side.
 * @param rim Receives the mark.
 * @return True when it gets one.
 */
static bool rim_mark(Search *s, const Side *side, bool *rim) {
    const uint16_t *face = &s->model->indices[side->face];
    const uint32_t a = face[side->turn], b = face[(side->turn + 1u) % 3u], c = face[(side->turn + 2u) % 3u];
    float way[3];
    if (s->bone[a] != s->bone[b] || s->bone[b] != s->bone[c] ||
        !way_off(s->model->vertices[a].position, s->model->vertices[b].position, s->model->vertices[c].position, way))
        return false;
    rim[side->face + side->turn] = true;
    for (int axis = 0; axis < 3; ++axis) {
        s->sum[s->point[a]][axis] += way[axis];
        s->sum[s->point[b]][axis] += way[axis];
    }
    return true;
}

/**
 * Measures the box around the corners of the model.
 * @param model Pack model.
 * @return Its diagonal.
 */
static float model_size(const Pack_Model *model) {
    float square = 0.0f;
    for (int axis = 0; axis < 3; ++axis) {
        float low = model->vertices[0].position[axis], high = low;
        for (uint32_t v = 1; v < model->vertex_count; ++v) {
            low = fminf(low, model->vertices[v].position[axis]);
            high = fmaxf(high, model->vertices[v].position[axis]);
        }
        square += (high - low) * (high - low);
    }
    return sqrtf(square);
}

/**
 * Marks the rims that run along a rim of another shell and gives every vertex on them its way.
 * @param s Search with its sides in order.
 * @param out Receives the rims.
 * @return True when there is one.
 */
static bool rims_find(Search *s, R_Lips *out) {
    const float reach = model_size(s->model) * R_LIP_SHARE;
    bool any = false;
    rims_keep(s);
    for (size_t i = 0; i < s->side_count; ++i)
        if (rim_joins(s, &s->sides[i], reach) && rim_mark(s, &s->sides[i], out->rim))
            any = true;
    for (uint32_t v = 0; v < s->model->vertex_count; ++v) {
        const float *sum = s->sum[s->point[v]];
        const float length = sqrtf(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]);
        for (int axis = 0; axis < 3; ++axis)
            out->push[v][axis] = length > PUSH_LEAST ? sum[axis] / length * reach : 0.0f;
    }
    return any;
}

/**
 * Finds the open rims of a model that run along a rim of another shell.
 * @param model Pack model whose references all land inside its arrays.
 * @param out Receives the rims. R_LipsFree empties it.
 * @return True, or false when memory ran out. out is then empty.
 */
bool R_LipsFind(const Pack_Model *model, R_Lips *out) {
    *out = (R_Lips){0};
    const size_t vertices = model->vertex_count;
    size_t corners = 0;
    for (uint32_t p = 0; p < model->part_count; ++p)
        corners += model->parts[p].index_count;
    if (model->bone_count < 2u || corners == 0)
        return true;
    Search s = {.model = model,
                .corners = malloc(vertices * sizeof *s.corners),
                .bone = calloc(vertices, sizeof *s.bone),
                .point = malloc(vertices * sizeof *s.point),
                .shell = malloc(vertices * sizeof *s.shell),
                .sides = malloc(corners * sizeof *s.sides),
                .side_room = corners,
                .sum = calloc(vertices, sizeof *s.sum)};
    const bool by_vertex = s.corners && s.bone && s.point;
    const bool by_side = s.shell && s.sides && s.sum;
    bool ok = by_vertex && by_side;
    bool any = false;
    if (ok) {
        points_find(&s);
        if (sides_find(&s)) {
            out->rim = calloc(model->index_count, sizeof *out->rim);
            out->push = malloc(vertices * sizeof *out->push);
            ok = out->rim && out->push;
            any = ok && rims_find(&s, out);
        }
    }
    if (!any)
        R_LipsFree(out);
    free(s.corners);
    free(s.bone);
    free(s.point);
    free(s.shell);
    free(s.sides);
    free(s.sum);
    return ok;
}

/**
 * Frees the rims of a model.
 * @param lips Rims to empty.
 */
void R_LipsFree(R_Lips *lips) {
    free(lips->rim);
    free(lips->push);
    *lips = (R_Lips){0};
}
