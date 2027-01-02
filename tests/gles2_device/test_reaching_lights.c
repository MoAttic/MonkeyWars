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
static float list[(LIGHTS + 1) * (SYS_GPU_ROW_FLOATS + 1)]; /* the numbers, then a row for each light */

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

static uint32_t behind; /* the lamps that the last reach left out */

static uint32_t reach(void) { return Sys_GpuReachingLights(list, &set, &pass, &batch, &behind); }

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
                                                .strength = 1, .ball_square = 1e12f};
    set.tiles = &everywhere;
    set.tile_count = 1;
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

/** A wall of the kept level leaves out the lamps and the shots behind all of its faces, and no other draw does. */
static void behind_walls(void) {
    const R_Pass before = pass;
    const size_t shot = LEVEL;
    all_near();
    pass.baked = true;
    pass.mesh.world_mesh = 1;
    pass.mesh.box = (MoTechLightBox){.low = {-50, -50, 0}, .high = {50, 50, 0}};
    pass.mesh.faces = (MoTechLightBox){.low = {0, 0, 1}, .high = {0, 0, 1}};
    for (size_t light = SUNS; light < LIGHTS; ++light)
        memcpy(rows[light].position, (const float[3]){0, 0, light <= shot ? 40.0f : -40.0f}, sizeof rows[light].position);
    const uint32_t wall = reach();
    Test_Check(listed(wall, 0), "a sun has no place to stand behind a wall");
    Test_Check(listed(wall, shot) && !listed(wall, shot + 1), "a wall takes the shot before it and not the one behind it");
    Test_Check(behind == 1, "and counts it, so the wall keeps its program when it takes none");
    pass.mesh.faces.low.z = -1.0f;
    Test_Check(listed(reach(), shot + 1) && behind == 0, "a range that faces both ways takes both");
    pass.mesh.faces.low.z = 1.0f;
    pass.baked = false;
    Test_Check(listed(reach(), shot + 1), "a surface without baked light is lit by its bumps and keeps both");
    pass = before;
}

/** What each lit batch is, in a level with and without a light profile and outside of one. */
static void roles(void) {
    const R_Material plain = {0}, mapped = {.normal_map = 1};
    const R_Pass before = pass;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_BODY, "a fighter");
    Test_Check(Sys_GpuRoleOf(nullptr, &pass, &plain, 0) == SYS_ROLE_NONE, "a draw without lights");
    pass.pickup = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_THING, "a pickup");
    pass = before;
    pass.self_lit = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 0) == SYS_ROLE_SELF, "a self lit surface");
    pass = before;
    pass.relief = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_BODY, "relief asks for nothing without a map");
    Test_Check(Sys_GpuRoleOf(&set, &pass, &mapped, 3) == SYS_ROLE_THING, "relief under a map");
    pass = before;
    pass.body = false;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_THING, "a thing that is no body");
    pass.weapon_pass = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_WEAPON, "the weapon in the hand");
    pass.weapon_pass = false;
    pass.baked = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &mapped, 3) == SYS_ROLE_WALL, "a wall with a map");
    Test_Check(Sys_GpuRoleOf(&set, &pass, &mapped, 0) == SYS_ROLE_QUIET_WALL, "a wall that no light reaches");
    set.linear = false;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_RIG, "a level without a light profile");
    pass.baked = false;
    pass.weapon_pass = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_RIG_WEAPON, "the weapon in such a level");
    set.linear = true;
    pass = before;
    pass.rig = false;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &mapped, 3) == SYS_ROLE_LOOSE, "a draw that no level lights");
    pass.own_shadow = 1;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 3) == SYS_ROLE_PREVIEW, "a preview that shades itself");
    pass.own_shadow = 0;
    pass.relief = true;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &mapped, 0) == SYS_ROLE_PREVIEW, "a preview with relief");
    pass.relief = false;
    pass.lighting.enabled = true;
    pass.lighting.rim = 0.5f;
    Test_Check(Sys_GpuRoleOf(&set, &pass, &plain, 0) == SYS_ROLE_PREVIEW, "a preview with a light behind it");
    pass = before;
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
    rules();
    behind_walls();
    roles();
    return EXIT_SUCCESS;
}
