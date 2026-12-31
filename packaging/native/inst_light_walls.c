/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The walls of inst_light_walls.h. A machine that joined a product and a sum into one step would round otherwise and might
 * find another size, so that is off here. The private baker of the light lays its walls the same way, step by step. */
#include "packaging/native/inst_light_walls.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "packaging/native/inst_zip.h"

#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#endif

static const double FLAT = 0.999; /* the least cosine between two triangles of one wall */
static const double SMALLEST = 1e-12;

/** The direction a triangle faces. */
typedef double Normal[3];

/** An edge of a triangle, its ends in order. */
typedef struct {
    double ends[2][3];
    uint32_t piece, face;
} Edge;

static double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void cross(const double a[3], const double b[3], double out[3])
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static void minus(const double a[3], const double b[3], double out[3])
{
    for (int k = 0; k < 3; ++k) out[k] = a[k] - b[k];
}

/** Brings a vector to length 1, or to zero when it has none. */
static void to_unit(double v[3])
{
    const double length = sqrt(dot(v, v));
    for (int k = 0; k < 3; ++k) v[k] = length > SMALLEST ? v[k] / length : 0.0;
}

/** Gives the normal of a triangle, as long as twice its area. */
static void normal_of(const InstLightFace *face, double out[3])
{
    double a[3], b[3];
    minus(face->corner[1], face->corner[0], a);
    minus(face->corner[2], face->corner[0], b);
    cross(a, b, out);
}

/** Rounds to six decimals, as the text of the number would be. */
static double to_six(double value)
{
    char digits[400];
    const int length = snprintf(digits, sizeof digits, "%.6f", value);
    return length > 0 && (size_t)length < sizeof digits ? strtod(digits, nullptr) : value;
}

static int by_place(const double a[3], const double b[3])
{
    for (int k = 0; k < 3; ++k)
        if (a[k] != b[k]) return a[k] < b[k] ? -1 : 1;
    return 0;
}

static int same_edge(const Edge *a, const Edge *b)
{
    if (a->piece != b->piece) return a->piece < b->piece ? -1 : 1;
    const int first = by_place(a->ends[0], b->ends[0]);
    return first ? first : by_place(a->ends[1], b->ends[1]);
}

static int by_edge(const void *left, const void *right)
{
    const Edge *a = left, *b = right;
    const int order = same_edge(a, b);
    return order ? order : (a->face > b->face) - (a->face < b->face);
}

static uint32_t top_of(uint32_t *parent, uint32_t i)
{
    while (parent[i] != i) {
        parent[i] = parent[parent[i]];
        i = parent[i];
    }
    return i;
}

/** Joins the triangles that face one way at one edge, when they are two. More than two lie on each other. */
static void join_edge(const Edge *edges, size_t count, const double (*normals)[3], uint32_t *parent)
{
    for (size_t i = 0; i < count; ++i) {
        uint32_t same[2] = {0};
        size_t found = 0;
        for (size_t k = 0; k < count; ++k)
            if (dot(normals[edges[i].face], normals[edges[k].face]) > FLAT) {
                if (found < 2) same[found] = edges[k].face;
                ++found;
            }
        if (found != 2) continue;
        const uint32_t one = top_of(parent, same[0]), other = top_of(parent, same[1]);
        if (one > other)
            parent[one] = other;
        else
            parent[other] = one;
    }
}

/**
 * Finds the wall of each face, named by its first face.
 * @return The names, freed by the caller, or nullptr when memory is gone.
 */
static uint32_t *group_faces(const InstLightFace *faces, size_t count)
{
    Edge *edges = calloc(count, 3 * sizeof *edges);
    Normal *normals = calloc(count, sizeof *normals);
    uint32_t *parent = calloc(count, sizeof *parent);
    if (edges && normals && parent) {
        for (size_t i = 0; i < 3 * count; ++i) {
            const InstLightFace *face = &faces[i / 3];
            const double *a = face->corner[i % 3], *b = face->corner[(i + 1) % 3];
            const bool turned = by_place(a, b) > 0;
            edges[i].piece = face->piece;
            edges[i].face = (uint32_t)(i / 3);
            memcpy(edges[i].ends[0], turned ? b : a, sizeof edges[i].ends[0]);
            memcpy(edges[i].ends[1], turned ? a : b, sizeof edges[i].ends[1]);
        }
        for (size_t i = 0; i < count; ++i) {
            normal_of(&faces[i], normals[i]);
            to_unit(normals[i]);
            parent[i] = (uint32_t)i;
        }
        qsort(edges, 3 * count, sizeof *edges, by_edge);
        for (size_t start = 0, end; start < 3 * count; start = end) {
            for (end = start + 1; end < 3 * count && !same_edge(&edges[start], &edges[end]); ++end) {
            }
            join_edge(edges + start, end - start, (const double (*)[3])normals, parent);
        }
        for (size_t i = 0; i < count; ++i) parent[i] = top_of(parent, (uint32_t)i);
    } else {
        free(parent);
        parent = nullptr;
    }
    free(edges);
    free(normals);
    return parent;
}

/** Gives the least and the largest place along an axis of the corners of a wall. */
static void extent(const InstLightFace *faces, const uint32_t *members, size_t count, const double axis[3], double out[2])
{
    out[0] = HUGE_VAL;
    out[1] = -HUGE_VAL;
    for (size_t i = 0; i < 3 * count; ++i) {
        const double value = dot(faces[members[i / 3]].corner[i % 3], axis);
        out[0] = fmin(out[0], value);
        out[1] = fmax(out[1], value);
    }
}

/**
 * Finds the axes of a wall. The first runs along the side that gives the smallest rectangle. Of equal ones the longest side wins.
 * @return False when no side has a length.
 */
static bool set_axes(InstLightWall *wall, const InstLightFace *faces, const uint32_t *members)
{
    double largest = -1.0, best = HUGE_VAL, longest = 0.0, normal[3] = {0};
    for (size_t i = 0; i < wall->count; ++i) {
        double facing[3];
        normal_of(&faces[members[i]], facing);
        if (dot(facing, facing) > largest) {
            largest = dot(facing, facing);
            to_unit(facing);
            memcpy(normal, facing, sizeof normal);
        }
    }
    bool chosen = false;
    for (size_t i = 0; i < 3 * wall->count; ++i) {
        const InstLightFace *face = &faces[members[i / 3]];
        double way[3], second[3], across[2], down[2];
        minus(face->corner[(i + 1) % 3], face->corner[i % 3], way);
        if (way[0] == 0.0 && way[1] == 0.0 && way[2] == 0.0) continue;
        const double length = to_six(dot(way, way));
        to_unit(way);
        cross(normal, way, second);
        to_unit(second);
        extent(faces, members, wall->count, way, across);
        extent(faces, members, wall->count, second, down);
        const double size = to_six((across[1] - across[0]) * (down[1] - down[0]));
        const bool longer = size == best && length > longest;
        if (size < best || longer) {
            best = size;
            longest = length;
            memcpy(wall->axes[0], way, sizeof way);
            memcpy(wall->axes[1], second, sizeof second);
            chosen = true;
        }
    }
    return chosen;
}

/** Sets the axes and the size of a wall and puts the corners of its faces into its texels. */
static bool measure(InstLightWall *wall, const InstLightFace *faces, const uint32_t *members, double density, double (*where)[3][2])
{
    if (!set_axes(wall, faces, members)) return false;
    for (int k = 0; k < 2; ++k) {
        double ends[2];
        extent(faces, members, wall->count, wall->axes[k], ends);
        const double wide = ends[1] - ends[0];
        if (!(wide * density < INST_LIGHT_HIGHEST - 2)) return false;
        wall->low[k] = ends[0];
        wall->size[k] = (int)(wide * density) + 2;
        wall->scale[k] = wide > 1e-6 ? (wall->size[k] - 1) / wide : 0.0;
    }
    for (size_t i = 0; i < 6 * wall->count; ++i) {
        const uint32_t face = members[i / 6];
        const size_t corner = i / 2 % 3, k = i % 2;
        where[face][corner][k] = (dot(faces[face].corner[corner], wall->axes[k]) - wall->low[k]) * wall->scale[k];
    }
    return wall->size[0] <= INST_LIGHT_WIDTH;
}

/** A wall in the order in which the image takes them. */
typedef struct {
    int size[2];
    size_t wall;
} Laid;

static int by_size(const void *left, const void *right)
{
    const Laid *a = left, *b = right;
    if (a->size[1] != b->size[1]) return b->size[1] - a->size[1];
    if (a->size[0] != b->size[0]) return b->size[0] - a->size[0];
    return a->wall < b->wall ? -1 : a->wall > b->wall;
}

/** Lays the walls in rows, the tallest first. */
static bool lay(InstLightWalls *out)
{
    Laid *order = calloc(out->count, sizeof *order);
    if (!order) return false;
    for (size_t i = 0; i < out->count; ++i)
        order[i] = (Laid){{out->walls[i].size[0], out->walls[i].size[1]}, i};
    qsort(order, out->count, sizeof *order, by_size);
    int x = 0, y = 0, row = 0;
    for (size_t i = 0; i < out->count; ++i) {
        InstLightWall *wall = &out->walls[order[i].wall];
        if (x + wall->size[0] > INST_LIGHT_WIDTH) {
            x = 0;
            y += row;
            row = 0;
        }
        wall->corner[0] = x;
        wall->corner[1] = y;
        x += wall->size[0];
        row = wall->size[1] > row ? wall->size[1] : row;
        if (y > INST_LIGHT_HIGHEST) break;
    }
    free(order);
    out->height = (size_t)y + (size_t)row;
    return out->height <= INST_LIGHT_HIGHEST;
}

/** A wall with what the light file sorts it by. */
typedef struct {
    double key[11];
    uint32_t wall;
} Placed;

static int by_key(const void *left, const void *right)
{
    const Placed *a = left, *b = right;
    for (size_t i = 0; i < sizeof a->key / sizeof *a->key; ++i)
        if (a->key[i] != b->key[i]) return a->key[i] < b->key[i] ? -1 : 1;
    return (a->wall > b->wall) - (a->wall < b->wall);
}

/** Lists the walls in the order of the light file: by size, then by the box around each in the level and by the way it faces. */
static bool put_in_order(const InstLightFace *faces, InstLightWalls *out)
{
    Placed *rows = calloc(out->count, sizeof *rows);
    out->order = calloc(out->count, sizeof *out->order);
    const bool good = rows && out->order;
    for (size_t i = 0; good && i < out->count; ++i) {
        const InstLightWall *wall = &out->walls[i];
        double facing[3];
        cross(wall->axes[0], wall->axes[1], facing);
        rows[i] = (Placed){.key = {-wall->size[1], -wall->size[0]}, .wall = (uint32_t)i};
        for (int k = 0; k < 3; ++k) {
            double low = HUGE_VAL, high = -HUGE_VAL;
            for (size_t c = 0; c < 3 * wall->count; ++c) {
                const double at = faces[out->members[wall->first + c / 3]].corner[c % 3][k];
                low = fmin(low, at);
                high = fmax(high, at);
            }
            rows[i].key[2 + k] = low;
            rows[i].key[5 + k] = high;
            rows[i].key[8 + k] = facing[k];
        }
    }
    if (good) qsort(rows, out->count, sizeof *rows, by_key);
    for (size_t i = 0; good && i < out->count; ++i) out->order[i] = rows[i].wall;
    free(rows);
    return good;
}

/** Numbers the walls in the order of their first face, and lists the faces of each. */
static void list_members(const uint32_t *group, size_t count, InstLightWalls *out)
{
    for (size_t i = 0; i < count; ++i) {
        out->of[i] = group[i] == i ? (uint32_t)out->count++ : out->of[group[i]];
        ++out->walls[out->of[i]].count;
    }
    for (size_t i = 1; i < out->count; ++i) out->walls[i].first = out->walls[i - 1].first + out->walls[i - 1].count;
    for (size_t i = 0; i < out->count; ++i) out->walls[i].count = 0;
    for (size_t i = 0; i < count; ++i) {
        InstLightWall *wall = &out->walls[out->of[i]];
        out->members[wall->first + wall->count++] = (uint32_t)i;
    }
}

bool inst_light_walls_make(const InstLightFace *faces, size_t count, double density, InstLightWalls *out)
{
    *out = (InstLightWalls){0};
    if (!faces || !(density > 0.0)) return false;
    if (count == 0 || count > UINT32_MAX / 3) return false;
    uint32_t *group = group_faces(faces, count);
    out->walls = calloc(count, sizeof *out->walls);
    out->members = calloc(count, sizeof *out->members);
    out->where = calloc(count, sizeof *out->where);
    out->of = calloc(count, sizeof *out->of);
    const bool room = out->walls && out->members && out->where;
    bool good = group && out->of && room;
    if (good) list_members(group, count, out);
    free(group);
    for (size_t i = 0; good && i < out->count; ++i)
        good = measure(&out->walls[i], faces, out->members + out->walls[i].first, density, out->where);
    good = good && lay(out) && put_in_order(faces, out);
    if (!good) inst_light_walls_free(out);
    return good;
}

uint32_t inst_light_walls_check(const InstLightWalls *walls)
{
    uint8_t *bytes = malloc(walls->count * 8 + 1);
    if (!bytes) return 0;
    for (size_t i = 0; i < 8 * walls->count; ++i)
        bytes[i] = (uint8_t)((uint32_t)walls->walls[walls->order[i / 8]].size[i / 4 % 2] >> (8u * (i % 4)));
    const uint32_t out = inst_zip_crc32(bytes, 8 * walls->count);
    free(bytes);
    return out;
}

void inst_light_walls_free(InstLightWalls *walls)
{
    free(walls->walls);
    free(walls->members);
    free(walls->where);
    free(walls->of);
    free(walls->order);
    *walls = (InstLightWalls){0};
}
