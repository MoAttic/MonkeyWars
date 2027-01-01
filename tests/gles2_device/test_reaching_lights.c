/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The lights that a lit batch names for its fragment stage (Sys_GpuReachingLights). A light left out must give no pixel
 * of the batch anything, and a level full of lamps must leave a batch only the few around it. It needs no GPU.
 */
#include "sys/sys_gpu_reach.h"
#include "test_check.h"

#include "motech/status.h"

enum { LAMPS = 60, SUNS = 1, ROOM = 40, LEVEL = SUNS + LAMPS, SHOTS = 2, LIGHTS = LEVEL + SHOTS, ROUNDS = 400 };

static MoTechLightRow rows[LIGHTS];
static R_Vertex corners[3];
static const uint32_t order[3] = {0, 1, 2};
static const R_Batch batch = {.index_count = 3};
static R_BodyLight around;
static R_LightSet set = {.lights = rows, .light_count = LIGHTS, .world_light_count = LIGHTS, .rig_count = LEVEL - ROOM,
                         .room_count = ROOM, .rig_on = true, .linear = true};
static R_Pass pass;
static float list[SYS_REACHING_LIGHTS];

static uint32_t seed = 1;

/** A number from low to high, the same in every run. */
static float pick(float low, float high) {
    seed = seed * 1664525u + 1013904223u;
    return low + (high - low) * (float)(seed >> 8) / 16777215.0f;
}

static bool listed(uint32_t count, size_t light) {
    for (uint32_t i = 0; i < count; ++i)
        if (list[i] == (float)light)
            return true;
    return false;
}

static uint32_t reach(void) { return Sys_GpuReachingLights(list, &set, &pass, &batch); }

/** A level 2000 units wide, each lamp with a range of 100 to 300. The sun is light 0, and the last two lights are shots. */
static void make_level(void) {
    for (size_t i = 0; i < LIGHTS; ++i) {
        rows[i] = (MoTechLightRow){.radiance = {1, 1, 1}, .outer_cosine = -2.0f};
        if (i < SUNS)
            continue;
        rows[i].inverse_range = 1.0f / pick(100, 300);
        for (size_t axis = 0; axis < 3; ++axis)
            rows[i].position[axis] = pick(-1000, 1000);
    }
}

static void make_batch(void) {
    const float middle[3] = {pick(-1000, 1000), pick(-1000, 1000), pick(-1000, 1000)};
    for (size_t i = 0; i < 3; ++i)
        for (size_t axis = 0; axis < 3; ++axis)
            corners[i].position[axis] = middle[axis] + pick(-150, 150);
}

/** The square of the distance from a point of the triangle to a light, over the square of its range. */
static float share_of_range(size_t light) {
    float at[3], square = 0.0f;
    const float a = pick(0, 1), b = pick(0, 1 - a);
    for (size_t axis = 0; axis < 3; ++axis) {
        const float local = corners[0].position[axis] * a + corners[1].position[axis] * b + corners[2].position[axis] * (1 - a - b);
        at[axis] = local + pass.model[12 + axis] - rows[light].position[axis];
        square += at[axis] * at[axis];
    }
    return square * rows[light].inverse_range * rows[light].inverse_range;
}

static void nothing_is_lost(void) {
    uint64_t kept = 0;
    for (int round = 0; round < ROUNDS; ++round) {
        make_batch();
        const uint32_t count = reach();
        kept += count;
        Test_Check(listed(count, 0), "the sun reaches everything");
        for (size_t light = SUNS; light < LIGHTS; ++light)
            for (int spot = 0; spot < 20 && !listed(count, light); ++spot)
                Test_Check(share_of_range(light) >= 1.0f || light + 1 == LEVEL, "a light left out is black on the batch");
    }
    (void)printf("a batch steps through %.1f of %d lights\n", (double)kept / ROUNDS, LIGHTS);
    Test_Check(kept < (uint64_t)ROUNDS * LIGHTS / 8, "most lights of a level stay out of a batch");
}

/** Puts every light on the batch, so that only the rules of the pass leave one out. */
static void all_near(void) {
    for (size_t i = SUNS; i < LIGHTS; ++i) {
        rows[i].inverse_range = 0.001f;
        for (size_t axis = 0; axis < 3; ++axis)
            rows[i].position[axis] = corners[0].position[axis];
    }
}

static void rules(void) {
    const size_t room = LEVEL - ROOM;
    all_near();
    Test_Check(reach() == LIGHTS - 1 && !listed(LIGHTS - 1, LEVEL - 1), "a body takes every light but the one without a tile");
    around.share[5] = 0.0f;
    Test_Check(!listed(reach(), 5), "a lamp that a wall holds off a body stays out");
    around.share[5] = 1.0f;
    pass.baked = true;
    static const MoTechShadowTile everywhere = {.world_to_clip = {[0] = 1e-4f, [5] = 1e-4f, [10] = 1e-4f, [14] = 0.5f, [15] = 1},
                                                .strength = 1};
    set.tiles = &everywhere;
    rows[room].tile_count = 1.0f;
    const uint32_t wall = reach();
    Test_Check(listed(wall, room) && !listed(wall, room + 1), "a wall reads a lamp of its bake only under a shadow");
    Test_Check(wall == room + 1 + SHOTS, "and the lights of the level and the shots");
    rows[room].tile_count = 0.0f;
    pass.ui = true;
    Test_Check(reach() == room, "a wall without lights of the frame keeps those of the level");
    pass.ui = pass.baked = false;
    pass.rig = false;
    const uint32_t loose = reach();
    Test_Check(!listed(loose, 0) && listed(loose, LIGHTS - 1), "a pass without the rig takes no light of the level");
    pass.rig = pass.self_lit = true;
    Test_Check(reach() == 0, "a self lit surface takes none");
    pass.self_lit = false;
    set.linear = false;
    Test_Check(reach() == LIGHTS, "a level without a light profile has no such lamp");
    set.linear = true;
}

/** What each batch of a level is, and that a pass with a look or a light of its own takes the program that holds all. */
static void roles(void) {
    const R_Material plain = {0}, mapped = {.normal_map = 1};
    const R_Pass before = pass;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_BODY, "a fighter");
    Test_Check(Sys_GpuRoleOf(nullptr, &pass, &plain, 0) == SYS_ROLE_ANY, "a draw without lights");
    pass.pickup = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_ANY, "a pickup");
    pass = before;
    pass.self_lit = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 0) == SYS_ROLE_ANY, "a self lit surface");
    pass = before;
    pass.relief = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_BODY, "relief asks for nothing without a map");
    Test_Check(Sys_GpuRoleOf(&set, &pass, &mapped, 3) == SYS_ROLE_ANY, "relief under a map");
    pass = before;
    pass.body = false;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_ANY, "a thing that is no body");
    pass.weapon_pass = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_WEAPON, "the weapon in the hand");
    pass.weapon_pass = false;
    pass.baked = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &mapped, 3) == SYS_ROLE_WALL, "a wall with a map");
    Test_Check(Sys_GpuRoleOf(&set, &pass, &mapped, 0) == SYS_ROLE_QUIET_WALL, "a wall that no light reaches");
    set.linear = false;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_ANY, "a level without a light profile");
    set.linear = true;
    pass = before;
}

/** A spot that points away from the batch, or whose cone passes beside it, is black there. */
static void cones(void) {
    uint64_t left_out = 0;
    for (int round = 0; round < ROUNDS * 10; ++round) {
        make_batch();
        const float way[3] = {pick(-1, 1), pick(-1, 1), pick(-1, 1)};
        const float length = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
        MoTechLightRow spot = {.inverse_range = 0.0001f, .outer_cosine = pick(0.1f, 0.95f)};
        for (size_t axis = 0; axis < 3; ++axis) {
            spot.direction[axis] = way[axis] / length;
            spot.position[axis] = corners[0].position[axis] + pick(-600, 600);
        }
        const Sys_GpuBox box = Sys_GpuBatchBox(&pass, &batch);
        if (Sys_GpuInCone(&spot, &box))
            continue;
        ++left_out;
        for (int place = 0; place < 20; ++place) {
            float along = 0, square = 0;
            for (size_t axis = 0; axis < 3; ++axis) {
                const float off = pick(box.low[axis], box.high[axis]) - spot.position[axis];
                along += off * spot.direction[axis];
                square += off * off;
            }
            Test_Check(along <= spot.outer_cosine * sqrtf(square), "a spot left out is black on the batch");
        }
    }
    (void)printf("%llu of %d batches lie beside the cone\n", (unsigned long long)left_out, ROUNDS * 10);
    Test_Check(left_out > ROUNDS, "a cone leaves batches out");
}

/** A tile left out shades no place of the batch, by MoTech's own reading of the tile. */
static void tiles(void) {
    const MoTechLight lamp = {.type = MOTECH_LIGHT_POINT, .position = {0, 200, 0}, .attenuation = {.quadratic = 1, .range = 800}, .color = {1, 1, 1},
                              .intensity = 1000, .source_radius = 5};
    const MoTechShadowCaster body = {.center = {60, 80, 10}, .radius = 40, .id = 1};
    const MoTechVec3 eye = {0, 100, 300};
    const MoTechShadowRequest request = {.lights = &lamp, .casters = &body, .eyes = &eye, .light_count = 1, .caster_count = 1,
                                         .eye_count = 1,
                                         .budget = {.atlas_side = 1024, .tile_side_max = 256, .tile_side_min = 256,
                                                    .tile_count = 1, .tiles_per_caster = 1, .throw_length = 300}};
    MoTechShadowPlan plan = {0};
    Test_Check(motech_shadow_plan(&request, &plan) == MOTECH_OK && plan.tile_count == 1, "the lamp has a tile");
    uint64_t left_out = 0;
    for (int round = 0; round < ROUNDS * 10; ++round) {
        Sys_GpuBox box;
        for (size_t axis = 0; axis < 3; ++axis) {
            box.low[axis] = pick(-400, 400);
            box.high[axis] = box.low[axis] + pick(0, 150);
        }
        if (Sys_GpuTileMeets(&plan.tiles[0], &box))
            continue;
        ++left_out;
        for (int place = 0; place < 20; ++place) {
            const MoTechVec3 at = {pick(box.low[0], box.high[0]), pick(box.low[1], box.high[1]), pick(box.low[2], box.high[2])};
            const MoTechVec3 side = motech_vec3_normalize((MoTechVec3){pick(-1, 1), pick(-1, 1), pick(0.1f, 1)});
            MoTechVec3 read;
            Test_Check(!motech_shadow_project(&plan.tiles[0], at, side, &read), "a tile left out shades nothing of the batch");
        }
    }
    (void)printf("%llu of %d boxes lie off the tile\n", (unsigned long long)left_out, ROUNDS * 10);
    Test_Check(left_out > ROUNDS * 5, "a tile leaves most boxes out");
}

int main(void) {
    R_PassInit(&pass);
    pass.mesh = (R_Mesh){.vertices = corners, .vertex_count = 3, .indices = order, .index_count = 3};
    pass.has_mesh = pass.lit = pass.rig = pass.body = true;
    pass.lights = &set;
    pass.body_light = &around;
    for (size_t i = 0; i < R_LEVEL_LIGHTS; ++i)
        around.share[i] = 1.0f;
    memset(pass.model, 0, sizeof pass.model);
    pass.model[0] = pass.model[5] = pass.model[10] = pass.model[15] = 1.0f;
    pass.model[12] = 30.0f;
    make_level();
    nothing_is_lost();
    cones();
    tiles();
    rules();
    roles();
    return EXIT_SUCCESS;
}
