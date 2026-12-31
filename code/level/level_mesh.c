/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The triangle grid of a pack arena and the walls on its open edges. */
#include "level/level_mesh.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "level/level_build.h"
#include "motech/status.h"

enum { GRID_SIDE = 256, WALL_UNITS = 200, PROBES = 3, SLIDE_STEPS = 128 };

static constexpr float FLOOR_NORMAL_Y = 0.7f;  /* the slope threshold of the game's mesh trace */
static constexpr float CELL_UNITS = 200.0f;
static constexpr float PROBE_OUT = 10.0f;      /* how far past an edge a floor is looked for */
static constexpr float BODY_RADIUS = 40.96f;   /* of a fighter */
static constexpr float PROBE_STEP = 30.72f;    /* how far above the edge that floor may lie, the step of a fighter */
static constexpr float JUMP_BACK = 100.0f;     /* a fighter jumps this high, as the bake of the bots takes it */
static constexpr float LEAST_RISE = 0.05f;     /* a face whose normal rises by less than this is a wall, no bank */
static constexpr float WELD_PER_UNIT = 4.0f;   /* corners closer than a quarter unit are one corner */
static constexpr float PIECE_UNITS = 25.0f;    /* a wall is cut into pieces of this length, each with a height of its own */
static constexpr float LEAST_WALL = 1.0f;      /* a lower piece is left out */

struct LevelMesh {
    LevelTriangle *tris;
    uint32_t count, room;
    uint32_t filed;   /* the triangles the grid holds */
    float low[3], high[3];
    float cell[2];
    uint32_t side[2];
    uint32_t *start;  /* side[0] * side[1] + 1 offsets into items */
    uint32_t *items;
    uint64_t *seen;   /* scratch of one query, a bit for each triangle */
};

static void cross(float out[3], const float a[3], const float b[3]) {
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static float dot(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

static void subtract(float out[3], const float a[3], const float b[3]) {
    for (int k = 0; k < 3; ++k) out[k] = a[k] - b[k];
}

/* Adds a triangle with its front side normal. A triangle with no area is left out. */
static void add_triangle(LevelMesh *mesh, const float a[3], const float b[3], const float c[3], LevelTriangle kind) {
    LevelTriangle *tri = &mesh->tris[mesh->count];
    float ab[3], ac[3];
    subtract(ab, b, a);
    subtract(ac, c, a);
    cross(tri->normal, ab, ac);
    const float length = sqrtf(dot(tri->normal, tri->normal));
    if (!(length > 1e-3f)) return;
    for (int k = 0; k < 3; ++k) {
        tri->normal[k] /= length;
        tri->v[0][k] = a[k];
        tri->v[1][k] = b[k];
        tri->v[2][k] = c[k];
    }
    tri->water = kind.water;
    tri->surface = kind.surface;
    tri->wall = kind.wall;
    ++mesh->count;
}

static void triangle_box(const LevelTriangle *tri, float low[3], float high[3]) {
    for (int k = 0; k < 3; ++k) {
        low[k] = fminf(tri->v[0][k], fminf(tri->v[1][k], tri->v[2][k]));
        high[k] = fmaxf(tri->v[0][k], fmaxf(tri->v[1][k], tri->v[2][k]));
    }
}

static uint32_t cell_of(const LevelMesh *mesh, int axis, float at) {
    const float index = (at - mesh->low[(size_t)axis * 2]) / mesh->cell[axis];
    if (!(index > 0.0f)) return 0;
    return index >= (float)(mesh->side[axis] - 1) ? mesh->side[axis] - 1 : (uint32_t)index;
}

/* The cells a box covers, first and last of x and of z. */
static void cell_range(const LevelMesh *mesh, const float low[3], const float high[3], uint32_t first[2],
                       uint32_t last[2]) {
    for (int axis = 0; axis < 2; ++axis) {
        first[axis] = cell_of(mesh, axis, low[(size_t)axis * 2]);
        last[axis] = cell_of(mesh, axis, high[(size_t)axis * 2]);
    }
}

/* Counts triangle i in each cell its box touches, or with place files it there. False for a cell outside the grid. */
static bool file_triangle(LevelMesh *mesh, uint32_t i, bool place, size_t cells) {
    float low[3], high[3];
    uint32_t first[2], last[2];
    triangle_box(&mesh->tris[i], low, high);
    cell_range(mesh, low, high, first, last);
    for (uint32_t z = first[1]; z <= last[1]; ++z) {
        for (uint32_t x = first[0]; x <= last[0]; ++x) {
            const size_t at = (size_t)z * mesh->side[0] + x;
            if (at >= cells) return false;
            if (place) mesh->items[--mesh->start[at]] = i;
            else ++mesh->start[at];
        }
    }
    return true;
}

static bool build_grid(LevelMesh *mesh) {
    free(mesh->start);
    free(mesh->items);
    free(mesh->seen);
    mesh->start = mesh->items = nullptr;
    mesh->filed = mesh->count;
    for (int k = 0; k < 3; ++k) mesh->low[k] = mesh->high[k] = 0.0f;
    for (uint32_t i = 0; i < mesh->count; ++i) {
        float low[3], high[3];
        triangle_box(&mesh->tris[i], low, high);
        for (int k = 0; k < 3; ++k) {
            mesh->low[k] = i ? fminf(mesh->low[k], low[k]) : low[k];
            mesh->high[k] = i ? fmaxf(mesh->high[k], high[k]) : high[k];
        }
    }
    for (int axis = 0; axis < 2; ++axis) {
        const float span = mesh->high[(size_t)axis * 2] - mesh->low[(size_t)axis * 2];
        mesh->cell[axis] = fmaxf(CELL_UNITS, span / (GRID_SIDE - 1));
        mesh->side[axis] = (uint32_t)(span / mesh->cell[axis]) + 1;
    }
    const size_t cells = (size_t)mesh->side[0] * mesh->side[1];
    mesh->start = calloc(cells + 1, sizeof *mesh->start);
    mesh->seen = calloc(mesh->count / 64 + 1, sizeof *mesh->seen);
    if (!mesh->start || !mesh->seen) return false;
    /* The first pass counts each cell, the second files the triangles from the end of each cell backwards. */
    for (int pass = 0; pass < 2; ++pass) {
        for (uint32_t i = mesh->count; i-- > 0;) {
            if (!file_triangle(mesh, i, pass != 0, cells)) return false;
        }
        if (!pass) {
            for (size_t c = 1; c <= cells; ++c) mesh->start[c] += mesh->start[c - 1];
            mesh->items = malloc((mesh->start[cells] + 1) * sizeof *mesh->items);
            if (!mesh->items) return false;
        }
    }
    return true;
}

/* Marks the triangles that meet the box in the scratch bits and gives the words that hold a mark. */
static void gather(const LevelMesh *mesh, const float low[3], const float high[3], bool walls, size_t *from,
                   size_t *to) {
    memset(mesh->seen, 0, (mesh->filed / 64 + 1) * sizeof *mesh->seen);
    *from = mesh->filed / 64 + 1;
    *to = 0;
    if (!mesh->filed) return;
    uint32_t first[2], last[2];
    cell_range(mesh, low, high, first, last);
    for (uint32_t z = first[1]; z <= last[1]; ++z) {
        for (uint32_t x = first[0]; x <= last[0]; ++x) {
            const size_t cell = (size_t)z * mesh->side[0] + x;
            for (uint32_t n = mesh->start[cell]; n < mesh->start[cell + 1]; ++n) {
                const uint32_t i = mesh->items[n];
                if (mesh->tris[i].wall && !walls) continue;
                float tri_low[3], tri_high[3];
                triangle_box(&mesh->tris[i], tri_low, tri_high);
                bool meets = true;
                for (int k = 0; k < 3; ++k) meets = meets && tri_low[k] <= high[k] && tri_high[k] >= low[k];
                if (!meets) continue;
                mesh->seen[i / 64] |= UINT64_C(1) << (i % 64);
                if (i / 64 < *from) *from = i / 64;
                if (i / 64 + 1 > *to) *to = i / 64 + 1;
            }
        }
    }
}

size_t LevelMesh_Query(const LevelMesh *mesh, const float low[3], const float high[3], bool walls, uint32_t *out,
                       size_t cap) {
    size_t from, to, found = 0;
    gather(mesh, low, high, walls, &from, &to);
    for (size_t word = from; word < to; ++word) {
        for (uint64_t bits = mesh->seen[word]; bits; bits &= bits - 1) {
            if (found < cap) out[found] = (uint32_t)(word * 64) + (uint32_t)__builtin_ctzll(bits);
            ++found;
        }
    }
    return found;
}

const LevelTriangle *LevelMesh_Triangle(const LevelMesh *mesh, uint32_t index) { return &mesh->tris[index]; }

/* Moeller and Trumbore, both sides. */
static bool segment_hits(const LevelTriangle *tri, const float from[3], const float way[3]) {
    float ab[3], ac[3], p[3], s[3], q[3];
    subtract(ab, tri->v[1], tri->v[0]);
    subtract(ac, tri->v[2], tri->v[0]);
    cross(p, way, ac);
    const float det = dot(ab, p);
    if (fabsf(det) < 1e-6f) return false;
    subtract(s, from, tri->v[0]);
    const float u = dot(s, p) / det;
    if (u < 0.0f || u > 1.0f) return false;
    cross(q, s, ab);
    const float v = dot(way, q) / det;
    if (v < 0.0f || u + v > 1.0f) return false;
    const float t = dot(ac, q) / det;
    return t > 1e-4f && t < 1.0f - 1e-4f;
}

bool LevelMesh_Blocked(const LevelMesh *mesh, const float from[3], const float to[3]) {
    float low[3], high[3], way[3];
    for (int k = 0; k < 3; ++k) {
        low[k] = fminf(from[k], to[k]);
        high[k] = fmaxf(from[k], to[k]);
    }
    subtract(way, to, from);
    size_t first, end;
    gather(mesh, low, high, false, &first, &end);
    for (size_t word = first; word < end; ++word) {
        for (uint64_t bits = mesh->seen[word]; bits; bits &= bits - 1) {
            const uint32_t i = (uint32_t)(word * 64) + (uint32_t)__builtin_ctzll(bits);
            if (segment_hits(&mesh->tris[i], from, way)) return true;
        }
    }
    return false;
}

/* One edge of a floor or wall triangle, its corners welded and in a fixed order. */
typedef struct Edge {
    int32_t key[6];
    uint32_t tri;
    uint8_t corner;
    bool floor, rises;
} Edge;

static int edge_order(const void *a, const void *b) {
    const Edge *x = a, *y = b;
    return memcmp(x->key, y->key, sizeof x->key); /* any fixed order brings equal edges together */
}

static Edge edge_of(const LevelTriangle *tri, uint32_t index, uint8_t corner) {
    Edge edge = {.tri = index, .corner = corner, .floor = tri->normal[1] >= FLOOR_NORMAL_Y};
    const float *a = tri->v[corner], *b = tri->v[(corner + 1) % 3];
    int32_t ends[2][3];
    for (int k = 0; k < 3; ++k) {
        ends[0][k] = (int32_t)lroundf(a[k] * WELD_PER_UNIT);
        ends[1][k] = (int32_t)lroundf(b[k] * WELD_PER_UNIT);
    }
    const int low = memcmp(ends[0], ends[1], sizeof ends[0]) <= 0 ? 0 : 1;
    memcpy(edge.key, ends[low], sizeof ends[0]);
    memcpy(edge.key + 3, ends[1 - low], sizeof ends[0]);
    edge.rises = !edge.floor && tri->v[(corner + 2) % 3][1] > fminf(a[1], b[1]) + 1.0f;
    return edge;
}

/* The height of a triangle at a point seen from above. False where it does not reach. */
static bool height_at(const LevelTriangle *tri, const float at[3], float *height) {
    /* A triangle that faces up turns counter clockwise seen from above, and one that faces down clockwise. */
    const float turn = tri->normal[1] < 0.0f ? -1.0f : 1.0f;
    for (int e = 0; e < 3; ++e) {
        const float *a = tri->v[e], *b = tri->v[(e + 1) % 3];
        if (((b[2] - a[2]) * (at[0] - a[0]) - (b[0] - a[0]) * (at[2] - a[2])) * turn < -1e-3f) return false;
    }
    *height = tri->v[0][1] - (tri->normal[0] * (at[0] - tri->v[0][0]) + tri->normal[2] * (at[2] - tri->v[0][2])) /
                                 tri->normal[1];
    return true;
}

/* What lies under a point, or no more than a step above it. */
typedef struct Under {
    bool floor, bed;           /* a fighter stands on some of it, and some of that lies under water */
    const LevelTriangle *bank; /* the highest face of it that is too steep to stand on, or null */
    float height, ground;      /* of the bank, and of the highest of the floor */
} Under;

static Under look_under(const LevelMesh *mesh, const float at[3]) {
    Under under = {0};
    const float low[3] = {at[0], mesh->low[1], at[2]};
    const float high[3] = {at[0], at[1] + PROBE_STEP, at[2]};
    size_t first, end;
    gather(mesh, low, high, false, &first, &end);
    for (size_t word = first; word < end; ++word) {
        for (uint64_t bits = mesh->seen[word]; bits; bits &= bits - 1) {
            const LevelTriangle *tri = &mesh->tris[word * 64 + (size_t)__builtin_ctzll(bits)];
            float height;
            if (tri->normal[1] < LEAST_RISE || !height_at(tri, at, &height) || height > at[1] + PROBE_STEP) continue;
            if (tri->normal[1] >= FLOOR_NORMAL_Y) {
                under.ground = under.floor ? fmaxf(under.ground, height) : height;
                under.floor = true;
                under.bed = under.bed || height < tri->water;
            } else if (!under.bank || height > under.height) {
                under.bank = tri;
                under.height = height;
            }
        }
    }
    return under;
}

/* True when a floor lies past the edge, or a bank that leads down into water or no deeper than a jump. The bake of the
 * bots proves a way out of all water. It proves none from the foot of a deep dry bank, so such an edge stays shut. */
static bool lands(const LevelMesh *mesh, const float from[3]) {
    float at[3] = {from[0], from[1], from[2]};
    for (int i = 0; i < SLIDE_STEPS; ++i) {
        const Under under = look_under(mesh, at);
        if (under.floor) return i == 0 || under.bed || from[1] - under.ground <= JUMP_BACK;
        if (!under.bank) return false;
        if (under.height < under.bank->water) return true;
        const float *normal = under.bank->normal;
        const float level = hypotf(normal[0], normal[2]);
        at[0] += normal[0] / level * PROBE_OUT;
        at[1] = under.height;
        at[2] += normal[2] / level * PROBE_OUT;
    }
    return false;
}

/* True when a fighter who steps over a point of an edge finds something to land on before his body is over it. A crack
 * that is narrower than that takes nobody. */
static bool goes_on(const LevelMesh *mesh, const float at[3], const float out[2]) {
    for (int i = 1; (float)i * PROBE_OUT <= BODY_RADIUS; ++i) {
        const float past = (float)i * PROBE_OUT;
        const float beyond[3] = {at[0] + out[0] * past, at[1], at[2] + out[1] * past};
        if (lands(mesh, beyond)) return true;
    }
    return false;
}

/* How high a wall may stand over a point of an edge: up to the lowest floor or ceiling over the point or right beside
 * it. A floor over it has walls of its own, and a wall that went on through it would stop who walks there. */
static float clear_over(const LevelMesh *mesh, const float at[3], const float out[2]) {
    static constexpr float beside[] = {-2.0f, 2.0f, PROBE_OUT};
    float clear = WALL_UNITS;
    for (size_t i = 0; i < sizeof beside / sizeof beside[0]; ++i) {
        const float low[3] = {at[0] + out[0] * beside[i], at[1], at[2] + out[1] * beside[i]};
        const float high[3] = {low[0], at[1] + (float)WALL_UNITS, low[2]};
        size_t first, end;
        gather(mesh, low, high, false, &first, &end);
        for (size_t word = first; word < end; ++word) {
            for (uint64_t bits = mesh->seen[word]; bits; bits &= bits - 1) {
                const LevelTriangle *tri = &mesh->tris[word * 64 + (size_t)__builtin_ctzll(bits)];
                float height;
                if (fabsf(tri->normal[1]) >= FLOOR_NORMAL_Y && height_at(tri, low, &height) &&
                    height > at[1] + PROBE_STEP) {
                    clear = fminf(clear, height - at[1]);
                }
            }
        }
    }
    return clear;
}

static bool wall_space(LevelMesh *mesh) {
    if (mesh->count + 2 <= mesh->room) return true;
    const uint32_t room = mesh->room * 2;
    LevelTriangle *grown = realloc(mesh->tris, (size_t)room * sizeof *grown);
    if (!grown) return false;
    mesh->tris = grown;
    mesh->room = room;
    return true;
}

/* Raises the wall of one edge, its front to the floor, in pieces. A piece stands where a part of it is open, so the floor
 * of a neighbour that meets the rest of a long edge stays free. It is as high as its clearest part, so what lies over a
 * part of it opens no gap. The grid is not told of walls until it is built again. */
static bool raise_wall(LevelMesh *mesh, const float a[3], const float b[3], uint16_t surface) {
    const float dx = b[0] - a[0], dz = b[2] - a[2], length = hypotf(dx, dz);
    if (!(length > 0.0f)) return true;
    const float out[2] = {-dz / length, dx / length};
    const int pieces = (int)(ceilf(length / PIECE_UNITS));
    const LevelTriangle kind = {.water = -INFINITY, .surface = surface, .wall = true};
    for (int i = 0; i < pieces; ++i) {
        float ends[2][3], height = 0.0f;
        bool open = false;
        for (int p = 0; p < PROBES; ++p) {
            const float t = ((float)i + (float)(2 * p + 1) / (2 * PROBES)) / (float)pieces;
            const float at[3] = {a[0] + dx * t, a[1] + (b[1] - a[1]) * t, a[2] + dz * t};
            open = open || !goes_on(mesh, at, out);
            height = fmaxf(height, clear_over(mesh, at, out));
        }
        if (!open || height < LEAST_WALL) continue;
        for (int end = 0; end < 2; ++end) {
            const float t = (float)(i + end) / (float)pieces;
            for (int k = 0; k < 3; ++k) ends[end][k] = end == pieces ? b[k] : a[k] + (b[k] - a[k]) * t;
        }
        const float tops[2][3] = {{ends[0][0], ends[0][1] + height, ends[0][2]}, {ends[1][0], ends[1][1] + height, ends[1][2]}};
        if (!wall_space(mesh)) return false;
        add_triangle(mesh, ends[1], ends[0], tops[0], kind);
        add_triangle(mesh, ends[1], tops[0], tops[1], kind);
    }
    return true;
}

static bool raise_walls(LevelMesh *mesh) {
    Edge *edges = malloc(((size_t)mesh->count * 3 + 1) * sizeof *edges);
    if (!edges) return false;
    size_t count = 0;
    for (uint32_t i = 0; i < mesh->count; ++i) {
        const LevelTriangle *tri = &mesh->tris[i];
        if (tri->normal[1] <= -FLOOR_NORMAL_Y) continue;
        for (uint8_t corner = 0; corner < 3; ++corner) edges[count++] = edge_of(tri, i, corner);
    }
    qsort(edges, count, sizeof *edges, edge_order);
    bool ok = true;
    for (size_t i = 0, next; ok && i < count; i = next) {
        size_t floors = 0, floor = 0;
        bool rises = false;
        for (next = i; next < count && !edge_order(&edges[i], &edges[next]); ++next) {
            if (edges[next].floor) {
                floor = next;
                ++floors;
            }
            rises = rises || edges[next].rises;
        }
        if (floors != 1 || rises) continue;
        const LevelTriangle tri = mesh->tris[edges[floor].tri]; /* a copy, for the list may move while it grows */
        const float *a = tri.v[edges[floor].corner], *b = tri.v[(edges[floor].corner + 1) % 3];
        ok = raise_wall(mesh, a, b, tri.surface);
    }
    free(edges);
    return ok;
}

int LevelMesh_Create(const Pack_ArenaFile *file, LevelMesh **out) {
    *out = nullptr;
    LevelMesh *mesh = calloc(1, sizeof *mesh);
    if (!mesh) return MOTECH_ERR_NOMEM;
    const Pack_CollisionMesh *solid = &file->solid;
    mesh->room = solid->tri_count + 64; /* and it grows with the walls */
    mesh->tris = malloc((size_t)mesh->room * sizeof *mesh->tris);
    if (!mesh->tris) goto fail;
    for (uint32_t i = 0; i < solid->tri_count; ++i) {
        const Pack_Surface *surface = &file->surfaces[solid->surface[i]];
        if (!surface->solid) continue;
        float corner[3][3];
        Level_TriangleToUnits(solid, i, corner);
        add_triangle(mesh, corner[0], corner[1], corner[2],
                     (LevelTriangle){.water = surface->wet ? surface->water_y * LEVEL_UNITS_PER_METRE : -INFINITY,
                                     .surface = solid->surface[i]});
    }
    if (!build_grid(mesh) || !raise_walls(mesh) || !build_grid(mesh)) goto fail;
    *out = mesh;
    return MOTECH_OK;
fail:
    LevelMesh_Destroy(mesh);
    return MOTECH_ERR_NOMEM;
}

void LevelMesh_Destroy(LevelMesh *mesh) {
    if (!mesh) return;
    free(mesh->tris);
    free(mesh->start);
    free(mesh->items);
    free(mesh->seen);
    free(mesh);
}
