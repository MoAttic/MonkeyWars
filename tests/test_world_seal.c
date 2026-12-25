/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The world seal (code/sys/sys_world_seal.c): which passes it follows and its rule on the CPU, which the shaders follow.
 * A T junction gap in fog red between two wall pixels is sealed with the wall's colour; a real edge, a slope, a wide
 * opening and a pixel outside the run's scissor stay as drawn. */
#include "sys/sys_world_seal.h"
#include "test_check.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 16, H = 6, CHANNELS = 4 };
static const uint8_t k_wall[CHANNELS] = {90, 110, 130, 255};
static const uint8_t k_fog[CHANNELS] = {255, 0, 0, 255};
static const float k_wall_depth = 0.5f, k_far = 1.0f, k_near = 0.25f;

static uint8_t image[W * H * CHANNELS], sealed[W * H * CHANNELS];
static float depth[W * H];

static void fill(const uint8_t rgba[CHANNELS], float z)
{
    for (int i = 0; i < W * H; ++i) {
        memcpy(image + (size_t)i * CHANNELS, rgba, CHANNELS);
        depth[i] = z;
    }
}

static void column(int x, const uint8_t rgba[CHANNELS], float z)
{
    for (int y = 0; y < H; ++y) {
        memcpy(image + (size_t)(y * W + x) * CHANNELS, rgba, CHANNELS);
        depth[y * W + x] = z;
    }
}

static int red_left(int x0, int x1)
{
    int red = 0;
    for (int y = 0; y < H; ++y)
        for (int x = x0; x < x1; ++x)
            red += memcmp(sealed + (size_t)(y * W + x) * CHANNELS, k_fog, CHANNELS) == 0;
    return red;
}

static void seals_one_and_two_pixel_gaps(void)
{
    fill(k_wall, k_wall_depth);
    column(5, k_fog, k_far);
    Sys_SealImage(image, depth, W, H, 0, 0, W, H, sealed);
    Test_Check(red_left(0, W) == 0, "a one pixel fog gap down a wall seam is sealed");
    Test_Check(memcmp(sealed + (size_t)(2 * W + 5) * CHANNELS, k_wall, CHANNELS) == 0, "the gap takes the wall's colour");

    fill(k_wall, k_wall_depth);
    column(5, k_fog, k_far);
    column(6, k_fog, k_far);
    Sys_SealImage(image, depth, W, H, 0, 0, W, H, sealed);
    Test_Check(red_left(0, W) == 0, "a two pixel fog gap is sealed");
}

static void leaves_real_edges_slopes_and_openings(void)
{
    /* A near wall against a far one: one side of each edge pixel is not nearer, so nothing is a gap. */
    fill(k_wall, k_wall_depth);
    for (int x = W / 2; x < W; ++x)
        column(x, k_fog, k_far);
    for (int x = 0; x < W / 2; ++x)
        column(x, k_wall, k_near);
    Sys_SealImage(image, depth, W, H, 0, 0, W, H, sealed);
    Test_Check(memcmp(sealed, image, sizeof image) == 0, "a real edge between near and far stays as drawn");

    /* A floor rising away: every pixel lies on the line its neighbours make. */
    for (int x = 0; x < W; ++x)
        column(x, k_wall, k_near + (float)x * (k_far - k_near) / (float)W);
    Sys_SealImage(image, depth, W, H, 0, 0, W, H, sealed);
    Test_Check(memcmp(sealed, image, sizeof image) == 0, "a slope is no gap");

    /* An opening three pixels wide onto the fog is a view, not a crack. */
    fill(k_wall, k_wall_depth);
    for (int x = 5; x < 5 + SYS_SEAL_MAX_GAP + 1; ++x)
        column(x, k_fog, k_far);
    Sys_SealImage(image, depth, W, H, 0, 0, W, H, sealed);
    Test_Check(red_left(0, W) == (SYS_SEAL_MAX_GAP + 1) * H, "a gap wider than the seal stays open");
}

static void keeps_to_the_run_scissor(void)
{
    fill(k_wall, k_wall_depth);
    column(3, k_fog, k_far);
    column(12, k_fog, k_far);
    Sys_SealImage(image, depth, W, H, 0, 0, W / 2, H, sealed);
    Test_Check(red_left(0, W / 2) == 0 && red_left(W / 2, W) == H, "only the run's scissor is sealed");
}

/* A pass of one batch: a world pass tests depth, a 2D pass does not. */
typedef struct {
    R_Pass pass;
    R_Batch batch;
    R_DrawState state;
} TestPass;

static void make_pass(TestPass *t, bool world, uint32_t clear_flags, int32_t sx, int32_t sy, uint32_t sw, uint32_t sh)
{
    memset(t, 0, sizeof *t);
    t->state.depth_test = world;
    t->pass.has_mesh = true;
    t->pass.mesh.batches = &t->batch;
    t->pass.mesh.batch_count = 1;
    t->pass.draw_states = &t->state;
    t->pass.draw_state_count = 1;
    t->pass.clear_flags = clear_flags;
    t->pass.scissor.enabled = true;
    t->pass.scissor.x = sx;
    t->pass.scissor.y = sy;
    t->pass.scissor.width = sw;
    t->pass.scissor.height = sh;
}

static void finds_the_world_runs(void)
{
    /* Two split screen panels: each its fog fill (2D), its world, its HUD (2D). The first panel's weapon follows a depth
     * clear and is a run of its own. */
    enum { PANEL_W = 320, PANEL_H = 240, TARGET_W = 640 };
    TestPass t[8];
    make_pass(&t[0], false, R_CLEAR_ALL, 0, 0, PANEL_W, PANEL_H);
    make_pass(&t[1], true, 0, 0, 0, PANEL_W, PANEL_H);
    make_pass(&t[2], true, 0, 0, 0, PANEL_W / 2, PANEL_H);
    make_pass(&t[3], true, R_CLEAR_DEPTH, 0, 0, PANEL_W, PANEL_H);
    make_pass(&t[4], false, 0, 0, 0, PANEL_W, PANEL_H);
    make_pass(&t[5], false, 0, PANEL_W, 0, PANEL_W, PANEL_H);
    make_pass(&t[6], true, 0, PANEL_W, 0, PANEL_W, PANEL_H);
    make_pass(&t[7], false, 0, PANEL_W, 0, PANEL_W, PANEL_H);
    R_Pass passes[8];
    for (int i = 0; i < 8; ++i)
        passes[i] = t[i].pass;
    SysSealRange *ranges = NULL;
    size_t count = 0, capacity = 0;
    Test_Check(Sys_WorldSealRanges(passes, 8, TARGET_W, PANEL_H, &ranges, &count, &capacity, realloc), "the runs are found");
    Test_Check(count == 3, "three runs: the first world, the weapon after its depth clear, the second world");
    if (count == 3) {
        Test_Check(ranges[0].last_pass == 2 && ranges[0].x0 == 0 && ranges[0].x1 == PANEL_W,
                   "the first world is sealed before the weapon's depth clear, over the union of its scissors");
        Test_Check(ranges[1].last_pass == 3, "the weapon is sealed before the HUD");
        Test_Check(ranges[2].last_pass == 6 && ranges[2].x0 == PANEL_W && ranges[2].x1 == TARGET_W,
                   "the second panel is sealed inside its own scissor");
    }
    Test_Check(Sys_WorldSealRanges(passes, 1, TARGET_W, PANEL_H, &ranges, &count, &capacity, realloc) && count == 0,
               "a frame with no world has nothing to seal");
    free(ranges);
}

int main(void)
{
    seals_one_and_two_pixel_gaps();
    leaves_real_edges_slopes_and_openings();
    keeps_to_the_run_scissor();
    finds_the_world_runs();
    puts("world_seal: all checks passed");
    return EXIT_SUCCESS;
}
