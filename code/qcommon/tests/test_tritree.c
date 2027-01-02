/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A walk over the box tree gives the triangles in the order of the mesh, leaves out none that reaches into the view, and looks at
 * few boxes of a large mesh. */
#include "qcommon/com_tritree.h"
#include "test_check.h"

#include <string.h>

enum { SIDE = 64, TILES = SIDE * SIDE * 2, MOST = 300, MESHES = 250, VIEWS = 8 };

static uint32_t s_state = 2463534242u;

static float roll(float low, float high) {
    s_state ^= s_state << 13U;
    s_state ^= s_state >> 17U;
    s_state ^= s_state << 5U;
    return low + (high - low) * ((float)(s_state >> 8U) / 16777216.0f);
}

/** Whether a triangle has its corners past no common side of the view, each corner rounded on its own way there. */
static bool reaches(const float corners[3][3], const float matrix[4][4], const float low[3], const float high[3]) {
    for (int a = 0; a < 3; ++a) {
        bool below = true, above = true;
        for (int i = 0; i < 3; ++i) {
            const float *p = corners[i];
            const float at = matrix[0][a] * p[0] + matrix[1][a] * p[1] + matrix[2][a] * p[2] + matrix[3][a];
            below = below && at < low[a];
            above = above && at > high[a];
        }
        if (below || above) {
            return false;
        }
    }
    return true;
}

static void random_matrix(float matrix[4][4]) {
    const float turn = roll(-3.2f, 3.2f), tilt = roll(-1.6f, 1.6f), scale = roll(0.1f, 4.0f), far = roll(0.0f, 1.0f) < 0.5f ? 50.0f : 30000.0f;
    const float c = cosf(turn), s = sinf(turn), ct = cosf(tilt), st = sinf(tilt);
    const float made[4][4] = {{c * scale, 0, -s * scale, 0},
                              {s * st * scale, ct * scale, c * st * scale, 0},
                              {s * ct * scale, -st * scale, c * ct * scale, 0},
                              {roll(-far, far), roll(-far, far), roll(-far, far), 1}};
    memcpy(matrix, made, sizeof made);
}

/** Walks a tree, checks the order, and notes each triangle the view does not miss. Gives the boxes it looked at. */
static uint32_t walk(const Com_TriTree *tree, const Com_TriView *view, bool *seen) {
    uint32_t looked = 0, next = 0;
    for (uint32_t node = 0; node < tree->count; ++looked) {
        if (Com_TriViewMisses(view, &tree->nodes[node])) {
            Test_Check(tree->nodes[node].past > node, "a walk goes on");
            node = tree->nodes[node].past;
            continue;
        }
        for (uint32_t i = Com_TriLeafFirst(tree, node); i < Com_TriLeafEnd(tree, node); ++i) {
            Test_Check(i >= next, "the triangles come in the order of the mesh");
            next = i + 1;
            seen[i] = true;
        }
        ++node;
    }
    return looked;
}

static void check_random(void) {
    static float positions[MOST * 3][3];
    static uint16_t indices[MOST * 3];
    int kept = 0, dropped = 0;
    for (int mesh = 0; mesh < MESHES; ++mesh) {
        const uint32_t count = (uint32_t)roll(1.0f, (float)MOST);
        for (uint32_t i = 0; i < count * 3; ++i) {
            const float *of = i % 3 == 0 ? (const float[3]){roll(-500, 500), roll(-500, 500), roll(-500, 500)} : positions[i - i % 3];
            const float size = i % 3 == 0 ? 0.0f : 60.0f;
            for (int c = 0; c < 3; ++c) {
                positions[i][c] = of[c] + roll(-size, size);
            }
            indices[i] = (uint16_t)i;
        }
        if (mesh % 10 == 0) {
            positions[count][1] = NAN; /* one corner that is no number */
        }
        Com_TriTree tree;
        const Com_TriMesh of = {.positions = positions[0], .stride = sizeof positions[0], .indices = indices, .triangles = count};
        Test_Check(Com_TriTreeBuild(&tree, &of), "memory for a tree");
        for (int v = 0; v < VIEWS; ++v) {
            float matrix[4][4];
            random_matrix(matrix);
            const float *p = positions[(uint32_t)roll(0.0f, (float)(count * 3) - 1.0f)];
            float low[3], high[3];
            for (int a = 0; a < 3; ++a) {
                const float at = matrix[0][a] * p[0] + matrix[1][a] * p[1] + matrix[2][a] * p[2] + matrix[3][a];
                const float half = v % 2 ? 0.0f : roll(0.0f, 200.0f); /* a view without a width touches a corner */
                low[a] = isfinite(at) ? at - half : -half;
                high[a] = isfinite(at) ? at + half : half;
            }
            Com_TriView view;
            float reach[3] = {0};
            Com_TriTreeReach(reach, &tree);
            Com_TriViewStart(&view, matrix, low, high, reach);
            bool seen[MOST] = {0};
            (void)walk(&tree, &view, seen);
            for (uint32_t i = 0; i < count; ++i) {
                Test_Check(seen[i] || !reaches(&positions[(size_t)i * 3], matrix, low, high), "a triangle in the view is never left out");
                kept += seen[i];
                dropped += !seen[i];
            }
        }
        Com_TriTreeFree(&tree);
    }
    Test_Check(dropped > kept, "the boxes leave out most of what a small view does not hold");
}

static void check_floor(void) {
    static float positions[(SIDE + 1) * (SIDE + 1)][3];
    static uint16_t indices[TILES * 3];
    static bool seen[TILES];
    uint32_t count = 0;
    for (int z = 0; z <= SIDE; ++z) {
        for (int x = 0; x <= SIDE; ++x) {
            memcpy(positions[z * (SIDE + 1) + x], (const float[3]){(float)x, 0, (float)z}, sizeof positions[0]);
        }
    }
    for (int z = 0; z < SIDE; ++z) {
        for (int x = 0; x < SIDE; ++x) {
            const uint16_t a = (uint16_t)(z * (SIDE + 1) + x), b = (uint16_t)(a + 1), c = (uint16_t)(a + SIDE + 1), d = (uint16_t)(c + 1);
            const uint16_t both[6] = {a, c, b, b, c, d};
            memcpy(&indices[count], both, sizeof both);
            count += 6;
        }
    }
    static const float same[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};
    Com_TriTree tree;
    const Com_TriMesh floor = {.positions = positions[0], .stride = sizeof positions[0], .indices = indices, .triangles = TILES};
    Test_Check(Com_TriTreeBuild(&tree, &floor), "memory for a tree");
    Com_TriView view;
    float reach[3] = {0};
    Com_TriTreeReach(reach, &tree);
    Com_TriViewStart(&view, same, (const float[3]){20.2f, -1, 20.2f}, (const float[3]){20.8f, 1, 20.8f}, reach);
    const uint32_t looked = walk(&tree, &view, seen);
    Test_Check(looked < TILES / 40, "a sweep over a large floor looks at few boxes");
    Com_TriTreeFree(&tree);
    Test_Check(tree.nodes == nullptr && tree.count == 0, "a freed tree is empty");
}

int main(void) {
    Com_TriTree none;
    Test_Check(Com_TriTreeBuild(&none, &(Com_TriMesh){0}) && none.count == 0, "a mesh without triangles has no box");
    Com_TriTreeFree(&none);
    check_random();
    check_floor();
    puts("tritree: ok");
    return 0;
}
