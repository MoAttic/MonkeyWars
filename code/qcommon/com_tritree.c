/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_tritree.h"

#include <stdlib.h>

/* A run of this many triangles is looked at one by one. */
enum { LEAF_TRIANGLES = 4 };
/* What the two boxes of a cut cost a sweep, counted in triangles. */
static constexpr float CUT_COST = 2.0f;

typedef struct Box {
    float low[3], high[3];
} Box;

/** What a build works with: the box of each triangle, and for each triangle of a run the size of the box from it to the end. */
typedef struct Build {
    Box *boxes;
    float *tails;
    Com_TriNode *nodes;
    uint32_t count;
} Build;

static Box no_box(void) {
    return (Box){.low = {INFINITY, INFINITY, INFINITY}, .high = {-INFINITY, -INFINITY, -INFINITY}};
}

static void grow(Box *box, const Box *by) {
    for (int c = 0; c < 3; ++c) {
        box->low[c] = fminf(box->low[c], by->low[c]);
        box->high[c] = fmaxf(box->high[c], by->high[c]);
    }
}

/** Half the surface of a box, which tells how often a sweep meets it. */
static float surface(const Box *box) {
    const float x = box->high[0] - box->low[0], y = box->high[1] - box->low[1], z = box->high[2] - box->low[2];
    return x * y + y * z + z * x;
}

/** The box of a triangle. A corner that is no number makes it hold everything, so the exact test sees the triangle. */
static Box triangle_box(const Com_TriMesh *mesh, uint32_t triangle) {
    Box box = no_box();
    for (uint32_t corner = 0; corner < 3; ++corner) {
        const size_t vertex = mesh->indices[(size_t)triangle * 3 + corner];
        const float *const at = (const float *)(const void *)((const char *)mesh->positions + vertex * mesh->stride);
        for (int c = 0; c < 3; ++c) {
            const bool known = isfinite(at[c]);
            box.low[c] = known ? fminf(box.low[c], at[c]) : -INFINITY;
            box.high[c] = known ? fmaxf(box.high[c], at[c]) : INFINITY;
        }
    }
    return box;
}

/** Where to cut a run in two so that a sweep meets the least: the middle three quarters are weighed, which bounds the depth. Gives
 * the end of the run where no cut pays for its boxes. */
static uint32_t best_cut(const Build *build, uint32_t from, uint32_t to) {
    Box box = no_box();
    for (uint32_t i = to; i-- > from;) {
        grow(&box, &build->boxes[i]);
        build->tails[i] = surface(&box);
    }
    const uint32_t edge = (to - from) / 8 + 1;
    uint32_t cut = to;
    float least = build->tails[from] * ((float)(to - from) - CUT_COST);
    box = no_box();
    for (uint32_t i = from; i + edge < to; ++i) {
        grow(&box, &build->boxes[i]);
        const float cost = surface(&box) * (float)(i + 1 - from) + build->tails[i + 1] * (float)(to - i - 1);
        if (i + 1 >= from + edge && cost < least) {
            least = cost;
            cut = i + 1;
        }
    }
    return cut;
}

static void write_node(Build *build, uint32_t from, uint32_t to) {
    Box box = no_box();
    for (uint32_t i = from; i < to; ++i) {
        grow(&box, &build->boxes[i]);
    }
    Com_TriNode *const node = &build->nodes[build->count++];
    node->first = from;
    for (int c = 0; c < 3; ++c) {
        /* The half is rounded up, so that the box holds its corners. */
        node->middle[c] = box.low[c] * 0.5f + box.high[c] * 0.5f;
        node->half[c] = nextafterf(fmaxf(box.high[c] - node->middle[c], node->middle[c] - box.low[c]), INFINITY);
    }
}

/** Writes the box of a run and then the boxes in it. A cut leaves at most seven eighths of a run, so this goes no deeper than some
 * hundred and seventy for any count. */
static void build_run(Build *build, uint32_t from, uint32_t to) {
    const uint32_t self = build->count;
    write_node(build, from, to);
    if (to - from > LEAF_TRIANGLES) {
        const uint32_t cut = best_cut(build, from, to);
        if (cut != to) {
            build_run(build, from, cut);
            build_run(build, cut, to);
        }
    }
    build->nodes[self].past = build->count;
}

/** Writes the boxes of a mesh. Gives its nodes, or nothing when memory ran out. */
static Com_TriNode *write_nodes(Build *build, const Com_TriMesh *mesh) {
    const size_t triangles = mesh->triangles;
    build->nodes = malloc((triangles * 2 + 1) * sizeof *build->nodes);
    if (build->nodes == nullptr) {
        return nullptr;
    }
    for (uint32_t i = 0; i < mesh->triangles; ++i) {
        build->boxes[i] = triangle_box(mesh, i);
    }
    if (mesh->triangles != 0) {
        build_run(build, 0, mesh->triangles);
    }
    build->nodes[build->count] = (Com_TriNode){.first = mesh->triangles};
    Com_TriNode *const kept = realloc(build->nodes, ((size_t)build->count + 1) * sizeof *kept);
    return kept != nullptr ? kept : build->nodes;
}

bool Com_TriTreeBuild(Com_TriTree *tree, const Com_TriMesh *mesh) {
    const size_t room = (size_t)mesh->triangles + 1;
    *tree = (Com_TriTree){0};
    Build build = {0};
    build.boxes = malloc(room * sizeof *build.boxes);
    if (build.boxes == nullptr) {
        return false;
    }
    build.tails = malloc(room * sizeof *build.tails);
    if (build.tails != nullptr) {
        tree->nodes = write_nodes(&build, mesh);
        tree->count = build.count;
    }
    free(build.boxes);
    free(build.tails);
    return tree->nodes != nullptr;
}

void Com_TriTreeFree(Com_TriTree *tree) {
    free(tree->nodes);
    *tree = (Com_TriTree){0};
}
