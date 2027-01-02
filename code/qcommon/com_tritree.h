/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_TRITREE_H
#define COM_TRITREE_H
/**
 * @module A tree of boxes over the triangles of a mesh, for a sweep that looks along its own way. It holds numbers alone and knows
 * no game.
 *
 * The triangles keep the order of the file, since of two contacts at one place the first one counts. Each box holds a run of
 * triangles that follow each other, and the boxes stand in the order a walk meets them: a box, then what it holds. So a walk is one
 * loop, where a box that the view misses names the box to go on with:
 *
 *   for (uint32_t i = 0; i < tree->count;) {
 *       if (Com_TriViewMisses(&view, &tree->nodes[i])) { i = tree->nodes[i].past; continue; }
 *       for (uint32_t t = Com_TriLeafFirst(tree, i); t < Com_TriLeafEnd(tree, i); ++t) { ... }
 *       ++i;
 *   }
 *
 * What the view misses has all its corners past one side of the view, also after the rounding of a caller that brings every corner
 * into the view by itself.
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** One box: its middle, half its size, the box after everything it holds, and its first triangle. */
typedef struct Com_TriNode {
    float middle[3];
    uint32_t past;
    float half[3];
    uint32_t first;
} Com_TriNode;

/** The boxes of one mesh. One more node stands behind them, whose first is the number of triangles. */
typedef struct Com_TriTree {
    Com_TriNode *nodes;
    uint32_t count;
} Com_TriTree;

/** The corners of a mesh: a position every stride bytes, and three indices for each triangle. */
typedef struct Com_TriMesh {
    const float *positions;
    size_t stride;
    const uint16_t *indices;
    uint32_t triangles;
} Com_TriMesh;

/**
 * Builds the tree of a mesh.
 * @param tree Receives the tree, which Com_TriTreeFree ends.
 * @param mesh The mesh. The tree keeps nothing of it.
 * @return False when memory ran out, with an empty tree.
 */
bool Com_TriTreeBuild(Com_TriTree *tree, const Com_TriMesh *mesh);

/** Frees a tree and leaves it empty. */
void Com_TriTreeFree(Com_TriTree *tree);

/** Widens a reach so that it holds a tree: how far the boxes go from zero on each axis. A view may hold several trees. */
static inline void Com_TriTreeReach(float reach[3], const Com_TriTree *tree) {
    for (int c = 0; tree->count != 0 && c < 3; ++c) {
        const float far = fabsf(tree->nodes[0].middle[c]) + tree->nodes[0].half[c];
        reach[c] = far <= reach[c] ? reach[c] : far;
    }
}

/** The three axes of a view side by side. The fourth number is never looked at. */
typedef float Com_TriLanes __attribute__((vector_size(16)));

/** The box of a view that a mesh is seen in, ready for any number of its nodes. */
typedef struct Com_TriView {
    Com_TriLanes axis[3]; /* what x, y and z of the mesh give to each axis of the view */
    Com_TriLanes size[3]; /* the same without signs */
    Com_TriLanes low, high;
} Com_TriView;

/** Every lane with one number. */
static inline Com_TriLanes Com_TriSpread(float number) {
    return (Com_TriLanes){number, number, number, number};
}

/**
 * Starts a view.
 * @param view Receives the view.
 * @param matrix The way from the mesh into the view: three rows for x, y and z and one for the place, four numbers each.
 * @param low The lower end of the view on each axis.
 * @param high The upper end.
 * @param reach How far the mesh goes from its zero on each axis (Com_TriTreeReach), which tells how far a corner may round.
 */
static inline void Com_TriViewStart(Com_TriView *view, const float matrix[4][4], const float low[3], const float high[3],
                                    const float reach[3]) {
    /* A corner takes three products and three sums, each off by 6e-8 of its size at most. This is over ten times that. */
    static constexpr float ROUNDING = 4e-6f;
    const Com_TriLanes at = {matrix[3][0], matrix[3][1], matrix[3][2], 0.0f};
    Com_TriLanes off = {fabsf(matrix[3][0]), fabsf(matrix[3][1]), fabsf(matrix[3][2]), 0.0f};
    for (int c = 0; c < 3; ++c) {
        view->axis[c] = (Com_TriLanes){matrix[c][0], matrix[c][1], matrix[c][2], 0.0f};
        view->size[c] = (Com_TriLanes){fabsf(matrix[c][0]), fabsf(matrix[c][1]), fabsf(matrix[c][2]), 0.0f};
        off += view->size[c] * Com_TriSpread(reach[c]);
    }
    off *= Com_TriSpread(ROUNDING);
    view->low = (Com_TriLanes){low[0], low[1], low[2], -INFINITY} - at - off;
    view->high = (Com_TriLanes){high[0], high[1], high[2], INFINITY} - at + off;
}

/** Tells whether everything in a box lies past one side of the view. A box or a view that is no number is never missed. */
static inline bool Com_TriViewMisses(const Com_TriView *view, const Com_TriNode *node) {
    const Com_TriLanes at = view->axis[0] * Com_TriSpread(node->middle[0]) + view->axis[1] * Com_TriSpread(node->middle[1]) +
                            view->axis[2] * Com_TriSpread(node->middle[2]);
    const Com_TriLanes around = view->size[0] * Com_TriSpread(node->half[0]) + view->size[1] * Com_TriSpread(node->half[1]) +
                                view->size[2] * Com_TriSpread(node->half[2]);
    return __builtin_reduce_or((at - around > view->high) | (at + around < view->low)) != 0;
}

/** The first triangle a node holds by itself. */
static inline uint32_t Com_TriLeafFirst(const Com_TriTree *tree, uint32_t node) {
    return tree->nodes[node].first;
}

/** The end of the triangles a node holds by itself. A node with boxes in it holds none. */
static inline uint32_t Com_TriLeafEnd(const Com_TriTree *tree, uint32_t node) {
    return tree->nodes[node + 1].first;
}

#ifdef __cplusplus
}
#endif

#endif
