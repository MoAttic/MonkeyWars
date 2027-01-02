/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Test of the plans of a picture (sys_gpu_plan.h): which lights each draw lists, for more lights than a uniform block
 * would hold, that equal draws of many views share their lists, and which shadow tiles each light of a draw names.
 */
#include "sys/sys_gpu_plan.h"
#include "test_check.h"

enum { LIGHTS = 300, VIEWS = 9, LEVEL = 5, SPACING = 10 };

static MoTechLightRow rows[LIGHTS];
static const uint32_t triangle[3] = {0, 1, 2};
static const R_Material material = {.texture_index = R_TEXTURE_NONE};
static const R_Batch batch = {.index_count = 3};

/* Lamps in a line, each 10 units from the next and too short to reach the place of another. */
static void lamps_place(void) {
    for (int i = 0; i < LIGHTS; ++i)
        rows[i] = (MoTechLightRow){.position = {(float)(i * SPACING), 0.0f, 0.0f}, .inverse_range = 0.25f, .outer_cosine = -2.0f};
}

/* A lit pass of one triangle. */
static R_Pass pass_of(const R_LightSet *set, const R_Vertex *corners) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.has_mesh = true;
    pass.lit = true;
    pass.lights = set;
    pass.mesh = (R_Mesh){.vertices = corners,
                         .vertex_count = 3,
                         .indices = triangle,
                         .index_count = 3,
                         .materials = &material,
                         .material_count = 1,
                         .batches = &batch,
                         .batch_count = 1};
    return pass;
}

/* Number `at` of the list that starts in a row of the light stream. */
static float listed(const Sys_GpuPlans *plans, const R_LightSet *set, uint32_t row, size_t at) {
    size_t count = 0;
    const float *lists = Sys_GpuPlansRows(plans, &count);
    const size_t first = Sys_GpuLightRows(set) * MOTECH_LIGHT_ROW_ROWS;
    Test_Check(row >= first && row - first + at / 4u < count, "a list lies behind the lights and inside the stream");
    Test_Check(Sys_GpuPlansList(plans, set, row) == lists + (row - first) * 4u, "a processor finds the same list");
    return Sys_GpuPlansList(plans, set, row)[at];
}

/* The row of light `at` of a batch. */
static Sys_GpuListedLight row_at(const Sys_GpuPlans *plans, const R_LightSet *set, const Sys_GpuBatchPlan *plan, size_t at) {
    const float *row = Sys_GpuPlansList(plans, set, plan->reaching_row) + Sys_GpuListedAt(plan->reaching_count) + at * SYS_GPU_ROW_FLOATS;
    return (Sys_GpuListedLight){.light = row[0], .first_tile = row[1], .end_tile = row[2], .sun = row[3]};
}

static void test_many_lights(void) {
    const R_LightSet set = {.lights = rows, .light_count = LIGHTS, .world_light_count = LIGHTS};
    static const R_Vertex small[3] = {{.position = {2499, 0, 0}}, {.position = {2501, 0, 0}}, {.position = {2500, 1, 0}}};
    static const R_Vertex wide[3] = {{.position = {0, -1, 0}}, {.position = {SPACING * LIGHTS, -1, 0}}, {.position = {0, 1, 0}}};
    R_Pass passes[VIEWS + 1];
    for (int view = 0; view < VIEWS; ++view)
        passes[view] = pass_of(&set, small);
    passes[VIEWS] = pass_of(&set, wide);
    const Sys_GpuPicture picture = {0};
    Sys_GpuPlans plans = {0};
    /* The second picture is planned in the memory of the first. */
    for (int time = 0; time < 2; ++time) {
        Test_Check(Sys_GpuPlansMake(&plans, passes, VIEWS + 1, &set, &picture) && plans.count == VIEWS + 1, "the picture is planned");
        for (int view = 0; view < VIEWS; ++view)
            Test_Check(plans.plans[view].reaching_count == 1 && plans.plans[view].reaching_row == plans.plans[0].reaching_row,
                       "every view lists the one lamp, in one place");
        Test_Check(listed(&plans, &set, plans.plans[0].reaching_row, 0) == 250.0f, "it is the lamp beside the draw");
        const Sys_GpuBatchPlan *all = &plans.plans[VIEWS];
        Test_Check(all->reaching_count == LIGHTS, "a draw takes every light that reaches it");
        for (size_t i = 0; i < LIGHTS; ++i)
            Test_Check(listed(&plans, &set, all->reaching_row, i) == (float)i && row_at(&plans, &set, all, i).light == (float)i,
                       "the lights keep their order");
    }
    Sys_GpuPlansFree(&plans);
}

static void test_shares(void) {
    R_LightSet set = {.lights = rows, .light_count = LEVEL, .world_light_count = LEVEL, .rig_count = 1, .room_count = LEVEL - 1,
                      .rig_on = true, .linear = true};
    rows[0].inverse_range = 0.0f; /* a sun */
    R_BodyLight around = {0};
    for (int i = 0; i < LEVEL; ++i) {
        set.channels[i] = (float)(i % 4);
        around.share[i] = 0.5f + (float)i;
    }
    static const R_Vertex corners[3] = {{.position = {9, 0, 0}}, {.position = {11, 0, 0}}, {.position = {10, 1, 0}}};
    R_Pass passes[3] = {pass_of(&set, corners), pass_of(&set, corners), pass_of(&set, corners)};
    for (int i = 0; i < 3; ++i)
        passes[i].rig = true;
    passes[0].baked = true;
    passes[1].body_light = &around;
    const Sys_GpuPicture picture = {0};
    Sys_GpuPlans plans = {0};
    Test_Check(Sys_GpuPlansMake(&plans, passes, 3, &set, &picture), "the picture is planned");
    for (size_t i = 0; i < LEVEL; ++i) {
        Test_Check(listed(&plans, &set, plans.plans[0].shares_row, i) == set.channels[i], "a wall lists its channels");
        Test_Check(listed(&plans, &set, plans.plans[1].shares_row, i) == around.share[i], "a body lists its shares");
        Test_Check(listed(&plans, &set, plans.plans[2].shares_row, i) == 0.0f, "a body that nothing measured takes none");
    }
    Sys_GpuPlansFree(&plans);
    lamps_place();
}

/* A tile whose matrix keeps every point of the test, so its ball alone bounds it. */
static MoTechShadowTile tile_at(float x, float radius) {
    return (MoTechShadowTile){.world_to_clip = {[0] = 1e-4f, [5] = 1e-4f, [10] = 1e-4f, [14] = 0.5f, [15] = 1.0f},
                              .strength = 1.0f,
                              .ball = {x, 0, 0},
                              .ball_square = radius * radius};
}

/* Each light names the run of its own tiles that reach the draw, and no tile where none does. */
static void test_tile_runs(void) {
    const MoTechShadowTile tiles[6] = {tile_at(20, 3), tile_at(900, 5), tile_at(10, 3), tile_at(900, 5), tile_at(18, 1), tile_at(900, 5)};
    const MoTechLightRow lights[3] = {{.outer_cosine = -2.0f, .first_tile = 1.0f, .tile_count = 1.0f},
                                      {.inverse_range = 0.01f, .outer_cosine = -2.0f, .first_tile = 1.0f, .tile_count = 5.0f},
                                      {.outer_cosine = -2.0f}};
    const R_LightSet set = {.lights = lights, .light_count = 3, .world_light_count = 3, .rig_count = 1, .room_count = 2,
                            .tiles = tiles, .tile_count = 6, .rig_on = true, .linear = true};
    static const R_Vertex corners[3] = {{.position = {0, 0, 0}}, {.position = {40, 0, 0}}, {.position = {0, 1, 0}}};
    R_Pass wall = pass_of(&set, corners);
    wall.rig = wall.baked = true;
    const Sys_GpuPicture picture = {0};
    Sys_GpuPlans plans = {0};
    Test_Check(Sys_GpuPlansMake(&plans, &wall, 1, &set, &picture), "the picture is planned");
    Test_Check(plans.plans[0].reaching_count == 2, "the wall takes the sun and the lamp");
    const Sys_GpuListedLight sun = row_at(&plans, &set, &plans.plans[0], 0), lamp = row_at(&plans, &set, &plans.plans[0], 1);
    Test_Check(sun.light == 0.0f && sun.sun == 1.0f && sun.first_tile == sun.end_tile, "no tile of the sun reaches the wall");
    Test_Check(lamp.light == 1.0f && lamp.sun == 0.0f, "the lamp has a place");
    Test_Check(lamp.first_tile == 2.0f && lamp.end_tile == 5.0f, "its run starts and ends at a tile that reaches the wall");
    Sys_GpuPlansFree(&plans);
}

static void test_no_lights(void) {
    static const R_Vertex corners[3] = {{.position = {0, 0, 0}}, {.position = {1, 0, 0}}, {.position = {0, 1, 0}}};
    R_Pass pass = pass_of(NULL, corners);
    pass.lit = false;
    const Sys_GpuPicture picture = {0};
    Sys_GpuPlans plans = {0};
    size_t count = 7;
    Test_Check(!Sys_GpuPlansRows(&plans, &count) && count == 0, "nothing planned, no rows");
    Test_Check(Sys_GpuPlansMake(&plans, &pass, 1, NULL, &picture), "a picture without lights is planned");
    Test_Check(plans.count == 1 && plans.plans[0].role == SYS_ROLE_NONE, "its draw is not lit");
    Test_Check(!Sys_GpuPlansRows(&plans, &count) && count == 0, "it lists nothing");
    Sys_GpuPlansFree(&plans);
}

int main(void) {
    lamps_place();
    test_many_lights();
    test_shares();
    test_tile_runs();
    test_no_lights();
    return 0;
}
