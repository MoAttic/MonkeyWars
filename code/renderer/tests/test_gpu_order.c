/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Test of the order in which solid walls draw (sys_gpu_order.h): from near to far, walls that touch in the order they came,
 * and nothing else moved. It needs no GPU.
 */
#include "sys/sys_gpu_order.h"
#include "test_check.h"

enum { MOST = 40, ROUNDS = 300 };

static const R_DrawState solid = {.depth_test = true, .depth_write = true, .cull_mode = R_CULL_BACK};
static const R_DrawState glass = {.depth_test = true, .blend_mode = R_BLEND_ALPHA};
static const R_Batch batch = {.index_count = 3};
static R_Pass passes[MOST];
static Sys_GpuOrder order;

/* A wall of the kept level, a cube around a place, seen from the origin along z. */
static R_Pass wall_at(float x, float z, float half) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.has_mesh = true;
    pass.draw_states = &solid;
    pass.draw_state_count = 1;
    pass.mesh = (R_Mesh){.world_mesh = 1, .batches = &batch, .batch_count = 1,
                         .box = {.low = {x - half, -half, z - half}, .high = {x + half, half, z + half}}};
    memset(pass.projection.matrix, 0, sizeof pass.projection.matrix);
    pass.projection.matrix[11] = 1.0f; /* clip w is z */
    return pass;
}

static bool ordered(size_t count, const uint32_t *wanted) {
    return Sys_GpuOrderMake(&order, passes, count) && memcmp(order.at, wanted, count * sizeof *order.at) == 0;
}

static void near_first(void) {
    passes[0] = wall_at(0, 5, 1);
    passes[1] = wall_at(0, 90, 1);
    passes[2] = wall_at(0, 30, 1);
    passes[3] = wall_at(0, 60, 1);
    Test_Check(ordered(4, (const uint32_t[]){0, 2, 3, 1}), "walls draw from near to far");
    passes[0] = wall_at(0, 200, 1);
    Test_Check(ordered(4, (const uint32_t[]){0, 2, 3, 1}), "the pass that opens the targets stays the first");
    Test_Check(ordered(1, (const uint32_t[]){0}), "a picture of one pass");
    Test_Check(Sys_GpuOrderMake(&order, passes, 0), "a picture of none");
}

static void touching(void) {
    passes[0] = wall_at(0, 5, 1);
    passes[1] = wall_at(0, 90, 10);
    passes[2] = wall_at(0, 70, 10);
    Test_Check(ordered(3, (const uint32_t[]){0, 1, 2}), "walls that touch keep their order");
    passes[2] = wall_at(0, 69.5f, 10);
    Test_Check(ordered(3, (const uint32_t[]){0, 1, 2}), "and so do walls with less than the gap between them");
    passes[2] = wall_at(0, 68, 10);
    Test_Check(ordered(3, (const uint32_t[]){0, 2, 1}), "walls apart change places");
    passes[2] = wall_at(40, 80, 15);
    Test_Check(ordered(3, (const uint32_t[]){0, 2, 1}), "also beside each other");
    passes[1] = wall_at(0, 90, 10);
    passes[2] = wall_at(0, 70, 10);
    passes[3] = wall_at(0, 30, 10);
    Test_Check(ordered(4, (const uint32_t[]){0, 3, 1, 2}), "a near wall passes two that touch each other");
}

/* What ends a run: other surfaces, a clear, another view. */
static void runs(void) {
    passes[0] = wall_at(0, 5, 1);
    passes[1] = wall_at(0, 90, 1);
    passes[3] = wall_at(0, 30, 1);
    static const uint32_t kept[4] = {0, 1, 2, 3};
    passes[2] = wall_at(0, 60, 1);
    passes[2].draw_states = &glass;
    Test_Check(ordered(4, kept), "no wall passes a blended surface");
    passes[2] = wall_at(0, 60, 1);
    passes[2].mesh.world_mesh = 0;
    Test_Check(ordered(4, kept), "nor a body");
    passes[2] = wall_at(0, 60, 1);
    passes[2].clear_flags = R_CLEAR_DEPTH;
    Test_Check(ordered(4, kept), "nor a clear");
    passes[2] = wall_at(0, 60, 1);
    passes[2].has_mesh = false;
    Test_Check(ordered(4, kept), "nor a pass without a mesh");
    passes[2] = wall_at(0, 60, 1);
    passes[2].viewport = (R_Viewport){.width = 10, .height = 10, .max_depth = 1, .enabled = true};
    passes[3].viewport = passes[2].viewport;
    Test_Check(ordered(4, (const uint32_t[]){0, 1, 3, 2}), "each view of a split screen has an order of its own");
    passes[3].projection.matrix[15] = 1.0f;
    Test_Check(ordered(4, kept), "and so has each camera");
}

/* A device finds the plans of a pass by the number of its first batch, wherever the pass draws. */
static void batches(void) {
    static const R_Batch two[2] = {{.index_count = 3}, {.index_count = 3}};
    passes[0] = wall_at(0, 5, 1);
    passes[1] = wall_at(0, 90, 1);
    passes[2] = wall_at(0, 30, 1);
    passes[3] = wall_at(0, 60, 1);
    passes[3].has_mesh = false;
    passes[4] = wall_at(0, 60, 1);
    passes[4].mesh.batches = two;
    passes[4].mesh.batch_count = 2;
    passes[5] = wall_at(0, 20, 1);
    Test_Check(ordered(6, (const uint32_t[]){0, 2, 1, 3, 4, 5}), "a pass of two batches keeps its place");
    static const uint32_t firsts[6] = {0, 1, 2, 3, 3, 5};
    Test_Check(memcmp(order.first_batches, firsts, sizeof firsts) == 0, "each pass names its first batch");
}

/* Of any walls each is drawn once, and two that do not lie apart keep their order. */
static void nothing_lost(void) {
    uint32_t seed = 1, moved = 0;
    for (int round = 0; round < ROUNDS; ++round) {
        for (size_t i = 0; i < MOST; ++i) {
            float at[3];
            for (size_t k = 0; k < 3; ++k) {
                seed = seed * 1664525u + 1013904223u;
                at[k] = (float)(seed >> 20) / 4096.0f;
            }
            passes[i] = wall_at(at[0] * 400.0f - 200.0f, at[1] * 400.0f - 50.0f, 1.0f + at[2] * 40.0f);
        }
        Test_Check(Sys_GpuOrderMake(&order, passes, MOST), "the order finds memory");
        size_t place[MOST];
        bool drawn[MOST] = {false};
        for (size_t i = 0; i < MOST; ++i) {
            Test_Check(order.at[i] < MOST && !drawn[order.at[i]], "each pass is drawn once");
            drawn[order.at[i]] = true;
            place[order.at[i]] = i;
            moved += order.at[i] != i;
        }
        for (size_t a = 0; a < MOST; ++a)
            for (size_t b = a + 1; b < MOST; ++b)
                Test_Check(place[a] < place[b] || Sys_GpuWallsApart(&passes[a].mesh.box, &passes[b].mesh.box),
                           "a wall passes only walls apart from it");
    }
    Test_Check(moved > 0, "walls moved");
}

int main(void) {
    near_first();
    touching();
    runs();
    batches();
    nothing_lost();
    Sys_GpuOrderFree(&order);
    Test_Check(!order.at && order.capacity == 0, "the order gives its memory back");
    return EXIT_SUCCESS;
}
