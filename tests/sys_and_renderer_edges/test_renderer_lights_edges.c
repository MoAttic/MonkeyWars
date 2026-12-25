/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the dynamic light sidecar, the lava glow and the particle light tables: broken and huge inputs, full
 * pools, and reuse after a reset. */
#include "renderer/r_lava_lights.h"
#include "renderer/r_lights.h"
#include "renderer/r_particle_lights.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

static bool near_value(float a, float b) { return fabsf(a - b) < 1e-3f; }

static void add_white(float x, float radius, float intensity, unsigned flags) {
    R_LightsAdd(x, 0.0f, 0.0f, radius, 1.0f, 1.0f, 1.0f, intensity, flags);
}

static void begin_at_origin(void) {
    static const float origin[3] = {0.0f, 0.0f, 0.0f};
    static const float forward[3] = {0.0f, 0.0f, -1.0f};
    R_LightsBeginFrame();
    R_LightsSetCamera(origin, forward);
}

static R_LightFrame commit(void) {
    R_LightFrame frame;
    R_LightsCommitFrame();
    R_LightsSnapshot(&frame);
    return frame;
}

static void test_broken_lights_are_refused(void) {
    static const float broken[] = {NAN, INFINITY, -INFINITY};
    R_LightsReset();
    begin_at_origin();
    /* x, y, z, radius, r, g, b, intensity, falloff, wrap, spec */
    for (unsigned slot = 0; slot < 11u; ++slot) {
        for (unsigned i = 0; i < sizeof broken / sizeof broken[0]; ++i) {
            float v[11] = {0.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 0.2f, 0.4f};
            v[slot] = broken[i];
            R_LightsAddEx(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10], R_LIGHT_WORLD);
        }
    }
    add_white(0.0f, 0.0f, 1.0f, R_LIGHT_WORLD);
    add_white(0.0f, -100.0f, 1.0f, R_LIGHT_WORLD);
    add_white(0.0f, 1.0f, 1.0f, R_LIGHT_WORLD);
    add_white(0.0f, 100.0f, 0.0f, R_LIGHT_WORLD);
    add_white(0.0f, 100.0f, -1.0f, R_LIGHT_WORLD);
    add_white(0.0f, 100.0f, R_LIGHT_VISIBLE_STEP, R_LIGHT_WORLD);
    R_LightsAdd(0.0f, 0.0f, 0.0f, 100.0f, 0.0f, 0.0f, 0.0f, 1.0f, R_LIGHT_WORLD);
    R_LightsAdd(0.0f, 0.0f, 0.0f, 100.0f, -1.0f, -FLT_MAX, 0.0f, 1.0f, R_LIGHT_WORLD);
    Test_Check(commit().count == 0, "no broken, empty or dark light enters the frame");
}

static void test_huge_values_clamp(void) {
    R_LightsReset();
    begin_at_origin();
    R_LightsAddEx(FLT_MAX, -FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX, -1.0f, 2.0f, FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX,
                  R_LIGHT_WORLD);
    R_LightsAddEx(0.0f, 0.0f, 0.0f, 1.5f, 1.0f, 1.0f, 1.0f, 1.0f, -FLT_MAX, -1.0f, -1.0f, R_LIGHT_WORLD);
    const R_LightFrame frame = commit();
    Test_Check(frame.count == 2, "finite values are taken however large");
    const R_DynamicLight *big = &frame.lights[0];
    Test_Check(big->pos[0] == FLT_MAX && big->pos[1] == -FLT_MAX, "a far position is kept");
    Test_Check(big->radius == R_LIGHT_RADIUS_MAX && big->intensity == R_LIGHT_INTENSITY_MAX, "reach and strength cap");
    Test_Check(big->color[0] == 1.0f && big->color[1] == 0.0f && big->color[2] == 1.0f, "colour caps");
    Test_Check(big->falloff == R_LIGHT_FALLOFF_MAX && big->wrap == R_LIGHT_WRAP_MAX &&
                   big->spec_scale == R_LIGHT_SPEC_MAX,
               "shaping caps");
    const R_DynamicLight *small = &frame.lights[1];
    Test_Check(small->radius == R_LIGHT_RADIUS_MIN && small->falloff == R_LIGHT_FALLOFF_MIN &&
                   small->wrap == R_LIGHT_WRAP_MIN && small->spec_scale == R_LIGHT_SPEC_MIN,
               "the low ends");
}

static void test_full_light_pool_and_reuse(void) {
    R_LightsReset();
    begin_at_origin();
    add_white(FLT_MAX, 100.0f, 1.0f, R_LIGHT_WORLD); /* worth nothing at the camera */
    for (int i = 1; i < R_MAX_DYNAMIC_LIGHTS; ++i)
        add_white((float)i * 100.0f, 100.0f, 1.0f, R_LIGHT_WORLD);
    add_white(1.0f, 100.0f, 1.0f, R_LIGHT_MUZZLE);
    R_LightFrame frame = commit();
    Test_Check(frame.count == R_MAX_DYNAMIC_LIGHTS, "the pool is full");
    Test_Check(frame.lights[0].flags == R_LIGHT_MUZZLE, "a near light takes the worthless slot");

    begin_at_origin();
    for (int i = 0; i < R_MAX_DYNAMIC_LIGHTS; ++i)
        add_white(10.0f, 100.0f, 1.0f, R_LIGHT_WORLD);
    add_white(10.0f, 100.0f, 1.0f, R_LIGHT_MUZZLE);
    add_white(100000.0f, 100.0f, 1.0f, R_LIGHT_MUZZLE);
    for (int i = 0; i < 984; ++i)
        add_white(10.0f, 100.0f, 0.5f, R_LIGHT_ROCKET);
    frame = commit();
    Test_Check(frame.count == R_MAX_DYNAMIC_LIGHTS, "a flood stays in the pool");
    for (int i = 0; i < frame.count; ++i)
        Test_Check(frame.lights[i].flags == R_LIGHT_WORLD, "an equal or weaker light displaces nothing");

    R_LightsReset();
    R_LightsSnapshot(&frame);
    Test_Check(frame.count == 0 && frame.caster_count == 0 && !frame.has_camera, "a reset empties the frame");
    begin_at_origin();
    add_white(0.0f, 100.0f, 1.0f, R_LIGHT_WORLD);
    Test_Check(commit().count == 1, "the pool is used again, with no afterglow of the old lights");
}

static void test_spark_saturation(void) {
    R_LightsReset();
    begin_at_origin();
    for (int i = 0; i < 984; ++i)
        add_white(50.0f, 100.0f, 2.0f, R_LIGHT_SPARK);
    const R_LightFrame frame = commit();
    Test_Check(frame.count == 1, "coincident sparks are one light");
    Test_Check(frame.lights[0].intensity == R_LIGHT_INTENSITY_MAX, "merged power caps");
    Test_Check(frame.lights[0].pos[0] == 50.0f, "the merged light stays in place");
}

static void test_camera_edges(void) {
    static const float origin[3] = {0.0f, 0.0f, 0.0f};
    static const float nan_point[3] = {0.0f, NAN, 0.0f};
    static const float forwards[][3] = {
        {0.0f, 0.0f, 0.0f}, {NAN, 0.0f, 0.0f}, {INFINITY, 0.0f, 0.0f}, {FLT_MAX, FLT_MAX, FLT_MAX}};
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera(NULL, origin);
    R_LightsSetCamera(origin, NULL);
    R_LightsSetCamera(nan_point, origin);
    Test_Check(!commit().has_camera, "a missing or broken camera is not taken");
    for (unsigned i = 0; i < sizeof forwards / sizeof forwards[0]; ++i) {
        R_LightsBeginFrame();
        R_LightsSetCamera(origin, forwards[i]);
        const R_LightFrame frame = commit();
        Test_Check(frame.has_camera && frame.camera_fwd[0] == 0.0f && frame.camera_fwd[1] == 0.0f &&
                       frame.camera_fwd[2] == -1.0f,
                   "an unusable direction looks ahead");
    }
    R_LightsSnapshot(NULL);
}

static void test_casters(void) {
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAddCaster(NAN, 0.0f, 0.0f, 32.0f);
    R_LightsAddCaster(0.0f, INFINITY, 0.0f, 32.0f);
    R_LightsAddCaster(0.0f, 0.0f, -INFINITY, 32.0f);
    R_LightsAddCaster(0.0f, 0.0f, 0.0f, NAN);
    R_LightsAddCaster(0.0f, 0.0f, 0.0f, INFINITY);
    R_LightsAddCaster(0.0f, 0.0f, 0.0f, -32.0f);
    R_LightsAddCaster(0.0f, 0.0f, 0.0f, 3.9f);
    Test_Check(commit().caster_count == 0, "no broken or tiny caster");

    R_LightsBeginFrame();
    for (int i = 0; i < R_MAX_SHADOW_CASTERS; ++i)
        R_LightsAddCaster((float)(i + 1) * 1000.0f, 0.0f, 0.0f, 4.0f);
    R_LightsAddCaster(1.0f, 0.0f, 0.0f, 32.0f);
    R_LightFrame frame = commit();
    Test_Check(frame.caster_count == R_MAX_SHADOW_CASTERS && frame.casters[0].position[0] == 1000.0f,
               "with no camera a full list keeps what it has");
    Test_Check(frame.casters[0].radius == R_CASTER_RADIUS_MIN, "a small caster grows to the least");

    begin_at_origin();
    for (int i = 0; i < R_MAX_SHADOW_CASTERS; ++i)
        R_LightsAddCaster(FLT_MAX / (float)(i + 1), 0.0f, 0.0f, FLT_MAX);
    for (int i = 0; i < R_MAX_SHADOW_CASTERS; ++i)
        R_LightsAddCaster((float)(i + 1) * 1000.0f, 0.0f, 0.0f, 32.0f);
    R_LightsAddCaster(FLT_MAX, 0.0f, 0.0f, 32.0f);
    R_LightsAddCaster(1000.0f, 0.0f, 0.0f, 64.0f);
    frame = commit();
    Test_Check(frame.caster_count == R_MAX_SHADOW_CASTERS, "the list stays full");
    for (int i = 0; i < frame.caster_count; ++i)
        Test_Check(frame.casters[i].position[0] <= 4000.0f, "near casters replace the far ones");
    float widest = 0.0f;
    for (int i = 0; i < frame.caster_count; ++i)
        widest = fmaxf(widest, frame.casters[i].radius);
    Test_Check(widest == 64.0f, "a second pass of one body widens its caster");
}

static void test_sources(void) {
    const uintptr_t node = UINTPTR_MAX;
    R_LightsReset();
    begin_at_origin();
    R_LightsDropSource(node);
    R_LightsAddWorld(node, 0.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 0.2f, 0.4f, R_LIGHT_WORLD);
    add_white(500.0f, 100.0f, 1.0f, R_LIGHT_WORLD);
    R_LightsDropSource(0u);
    R_LightsUpgradeSource(node, 1.0f, 0.0f, 0.0f, 200.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 0.2f, 0.4f, R_LIGHT_ROCKET);
    R_LightFrame frame = commit();
    Test_Check(frame.count == 2 && frame.lights[0].flags == R_LIGHT_ROCKET, "an upgrade replaces in place");

    R_LightsReset(); /* or the afterglow of the frame above would still hold the node's light */
    begin_at_origin();
    R_LightsAddWorld(node, 0.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 0.2f, 0.4f, R_LIGHT_PICKUP);
    R_LightsUpgradeSource(node, NAN, 0.0f, 0.0f, 200.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 0.2f, 0.4f, R_LIGHT_PICKUP);
    R_LightsUpgradeSource(0u, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 0.2f, 0.4f, R_LIGHT_PICKUP);
    frame = commit();
    for (int i = 0; i < frame.count; ++i)
        Test_Check(frame.lights[i].source != node, "a broken upgrade drops the light of its node");
}

static void test_settings_and_tail(void) {
    R_LightsReset();
    R_LightsSetMode(INT_MIN);
    Test_Check(R_LightsMode() == R_LIGHT_MODE_AUTHENTIC, "a mode below the span");
    R_LightsSetMode(INT_MAX);
    Test_Check(R_LightsMode() == R_LIGHT_MODE_DYNAMIC, "a mode above the span");
    R_LightsSetShadowQuality(INT_MIN);
    Test_Check(R_LightsShadowQuality() == R_SHADOW_OFF, "a quality below the span");
    R_LightsSetShadowQuality(INT_MAX);
    Test_Check(R_LightsShadowQuality() == R_SHADOW_HIGH, "a quality above the span");

    R_LightsSetWeaponLighting(-5);
    R_LightsSetPropLighting(INT_MIN);
    Test_Check(R_LightsWeaponLighting() == 1 && R_LightsPropLighting() == 1, "any nonzero switches on");
    R_LightsSetWeaponLighting(0);
    R_LightsSetPropLighting(0);
    begin_at_origin();
    add_white(0.0f, 100.0f, 1.0f, R_LIGHT_WORLD);
    const R_LightFrame off = commit();
    Test_Check(!off.weapon_lighting && !off.prop_lighting && off.count == 0 && off.mode == R_LIGHT_MODE_DYNAMIC,
               "off shows no light");
    R_LightsReset();
    Test_Check(R_LightsWeaponLighting() && R_LightsPropLighting() && R_LightsMode() == R_LIGHT_MODE_AUTHENTIC &&
                   R_LightsShadowQuality() == R_SHADOW_OFF,
               "a reset restores the settings");

    Test_Check(R_LightsTailFrames(INT_MIN) == 0 && R_LightsTailFrames(0) == 0, "no age, no tail");
    Test_Check(R_LightsTailFrames(1) == 1 && R_LightsTailFrames(37) == 12, "short and capped tails");
    Test_Check(R_LightsTailFrames(984) == R_LIGHT_TAIL_MAX_FRAMES && R_LightsTailFrames(INT_MAX) == 12, "capped");

    R_LightsBoost(NULL, NULL);
    float radius = -2.0f;
    float intensity = 0.0f;
    R_LightsBoost(&radius, &intensity);
    Test_Check(radius == -3.0f && intensity == 0.0f, "the boost only scales");
}

static void add_floor(float x, float z, float side) {
    const float a[3] = {x, 0.0f, z};
    const float b[3] = {x + side, 0.0f, z};
    const float c[3] = {x, 0.0f, z + side};
    R_LavaAddTriangle(a, b, c);
}

static void test_lava_broken_polygons(void) {
    static const float good[3] = {0.0f, 0.0f, 0.0f};
    static const float east[3] = {100.0f, 0.0f, 0.0f};
    static const float south[3] = {0.0f, 0.0f, 100.0f};
    static const float bad[][3] = {
        {NAN, 0.0f, 0.0f}, {0.0f, INFINITY, 0.0f}, {0.0f, 0.0f, -INFINITY}, {2.0e7f, 0.0f, 0.0f}};
    R_LavaReset();
    Test_Check(R_LavaNeedsScan(0u) && R_LavaNeedsScan(UINT_MAX), "a reset level needs its scan");
    R_LavaScanBegin(0u);
    Test_Check(!R_LavaNeedsScan(0u) && R_LavaNeedsScan(1u), "key zero is a level");
    R_LavaAddTriangle(NULL, east, south);
    R_LavaAddTriangle(good, NULL, south);
    R_LavaAddTriangle(good, east, NULL);
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        R_LavaAddTriangle(bad[i], east, south);
        R_LavaAddTriangle(good, bad[i], south);
        R_LavaAddTriangle(good, east, bad[i]);
    }
    R_LavaAddTriangle(good, good, good);
    add_floor(0.0f, 0.0f, 1.0f);
    R_LavaScanEnd();
    int count = -1;
    (void)R_LavaClusters(&count);
    (void)R_LavaClusters(NULL);
    Test_Check(count == 0 && R_LavaScannedTriangles() == 0, "broken and sliver polygons add nothing");
    Test_Check(R_LavaEmit(0.0f, 0.0f, 0.0f, 0.0f) == 0, "a level with no lava shines none");
}

static void test_lava_full_table_and_reuse(void) {
    R_LightsReset();
    R_LavaScanBegin(UINT_MAX);
    for (int i = 0; i < R_LAVA_MAX_CLUSTERS * 2; ++i)
        add_floor((float)(i - R_LAVA_MAX_CLUSTERS) * R_LAVA_CELL, -10000.0f, 100.0f);
    R_LavaScanEnd();
    int count = 0;
    const R_LavaCluster *clusters = R_LavaClusters(&count);
    Test_Check(count == R_LAVA_MAX_CLUSTERS, "the table fills");
    Test_Check(R_LavaScannedTriangles() == R_LAVA_MAX_CLUSTERS * 2 && R_LavaMergedTriangles() == R_LAVA_MAX_CLUSTERS,
               "the rest merge into the nearest");
    float area = 0.0f;
    for (int i = 0; i < count; ++i) {
        Test_Check(isfinite(clusters[i].pos[0]) && isfinite(clusters[i].extent), "finite clusters");
        area += clusters[i].area;
    }
    Test_Check(near_value(area / (5000.0f * (float)R_LAVA_MAX_CLUSTERS * 2.0f), 1.0f), "no lava is lost");

    int picked[R_LAVA_MAX_LIGHTS] = {-1, -1, -1};
    const float *first = clusters[10].pos; /* inside the row, with a neighbor on each side */
    Test_Check(R_LavaSelect(first[0], first[1], first[2], picked) == R_LAVA_MAX_LIGHTS && picked[0] == 10,
               "the nearest comes first");
    Test_Check(R_LavaSelect(NAN, 0.0f, 0.0f, picked) == 0 && R_LavaSelect(0.0f, INFINITY, 0.0f, picked) == 0 &&
                   R_LavaSelect(0.0f, 0.0f, -INFINITY, picked) == 0,
               "a broken camera picks nothing");
    Test_Check(R_LavaSelect(FLT_MAX, FLT_MAX, FLT_MAX, picked) == 0, "out of reach picks nothing");
    Test_Check(R_LavaSelect(first[0], first[1], first[2], NULL) == 0, "no output");

    begin_at_origin();
    Test_Check(R_LavaEmit(first[0], first[1], first[2], NAN) == R_LAVA_MAX_LIGHTS, "lava shines at a broken time");
    const R_LightFrame frame = commit();
    Test_Check(frame.count == R_LAVA_MAX_LIGHTS && frame.lights[0].flags == R_LIGHT_LAVA, "as lava lights");
    R_LightsSetPropLighting(0);
    Test_Check(R_LavaEmit(first[0], first[1], first[2], 0.0f) == 0, "lights off shows no lava");

    R_LightsReset();
    R_LavaScanBegin(7u);
    add_floor(0.0f, 0.0f, 100.0f);
    R_LavaScanEnd();
    (void)R_LavaClusters(&count);
    Test_Check(count == 1 && R_LavaScannedTriangles() == 1 && R_LavaMergedTriangles() == 0, "a new scan starts over");
}

static void test_lava_light_profile(void) {
    R_LavaCluster cluster = {{1.0f, 2.0f, 3.0f}, -FLT_MAX, -FLT_MAX};
    R_LavaLight zero;
    R_LavaLight light;
    R_LavaClusterLight(&cluster, 0, 0.0f, &zero);
    Test_Check(near_value(zero.intensity, 0.62f) && zero.radius == 260.0f, "a broken size gets the least glow");
    Test_Check(zero.pos[1] == 2.0f + R_LAVA_LIFT && zero.flags == R_LIGHT_LAVA, "lifted above the lava");
    R_LavaClusterLight(&cluster, 0, INFINITY, &light);
    Test_Check(light.intensity == zero.intensity, "an infinite time is time zero");
    R_LavaClusterLight(&cluster, 0, NAN, &light);
    Test_Check(light.intensity == zero.intensity, "so is no time");

    cluster.area = FLT_MAX;
    cluster.extent = FLT_MAX;
    static const unsigned rates[] = {37u, 984u};
    for (unsigned r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        for (unsigned i = 0; i < rates[r]; ++i) {
            R_LavaClusterLight(&cluster, INT_MAX, (float)i / (float)rates[r], &light);
            Test_Check(light.intensity >= 1.17f - 1e-3f && light.intensity <= 1.43f + 1e-3f, "the breath is bounded");
            Test_Check(light.radius == 820.0f, "the reach caps");
        }
    }
    R_LavaClusterLight(&cluster, INT_MIN, FLT_MAX, &light);
    Test_Check(isfinite(light.intensity), "a huge time stays finite");
    R_LavaClusterLight(NULL, 0, 0.0f, &light);
    Test_Check(light.radius == 0.0f && light.intensity == 0.0f && light.flags == 0u, "no cluster is no light");
    R_LavaClusterLight(&cluster, 0, 0.0f, NULL);

    const float first = R_LavaClock();
    Test_Check(first >= 0.0f && R_LavaClock() >= first, "the clock does not run back");
}

static void check_table(const R_ParticleLight *table, unsigned count,
                        const R_ParticleLight *(*find)(unsigned type)) {
    Test_Check(count > 0, "the table has rows");
    for (unsigned i = 0; i < count; ++i) {
        Test_Check(i == 0 || table[i - 1].type < table[i].type, "rows ascend with no repeat");
        Test_Check(find(table[i].type) == &table[i], "every row is found");
        Test_Check(table[i].radius > 1.0f && table[i].intensity > R_LIGHT_VISIBLE_STEP, "every row shows");
        Test_Check(!R_ParticleLightDark(table[i].type) || find != R_ParticleLightFor, "a dark type has no light");
    }
    Test_Check(!find(table[count - 1].type + 1u) && !find(UINT_MAX), "past the end");
}

static void test_particle_tables(void) {
    unsigned count = 0;
    const R_ParticleLight *table = R_ParticleLightTable(&count);
    Test_Check(R_ParticleLightTable(NULL) == table, "the count is optional");
    check_table(table, count, R_ParticleLightFor);
    table = R_PickupLightTable(&count);
    Test_Check(R_PickupLightTable(NULL) == table, "the pickup count is optional");
    check_table(table, count, R_PickupLight);
    table = R_ViewmodelFlashLightTable(&count);
    Test_Check(R_ViewmodelFlashLightTable(NULL) == table, "the flash count is optional");
    check_table(table, count, R_ViewmodelFlashLight);
    Test_Check(!R_ParticleLightFor(0u) && !R_PickupLight(0u) && !R_ViewmodelFlashLight(0u), "type zero shines none");

    const unsigned *dark = R_ParticleLightDarkTable(&count);
    Test_Check(count > 0 && R_ParticleLightDarkTable(NULL) == dark, "the dark list");
    for (unsigned i = 0; i < count; ++i) {
        Test_Check(i == 0 || dark[i - 1] < dark[i], "dark types ascend");
        Test_Check(R_ParticleLightDark(dark[i]) && !R_ParticleLightFor(dark[i]), "dark shines nothing");
    }
    Test_Check(!R_ParticleLightDark(0u) && !R_ParticleLightDark(UINT_MAX), "outside the dark list");
}

static void test_held_and_world_profiles(void) {
    Test_Check(!R_HeldWeaponLightFor(-1) && !R_HeldWeaponLightFor(INT_MIN) && !R_HeldWeaponLightFor(INT_MAX),
               "no such weapon");
    const R_HeldWeaponLight *hammer = R_HeldWeaponLightFor(0);
    Test_Check(hammer != NULL, "the hammer glows");
    if (hammer) {
        Test_Check(R_HeldWeaponLightProfile(hammer, INT_MIN) == &hammer->view_idle &&
                       R_HeldWeaponLightProfile(hammer, INT_MAX) == &hammer->view_idle,
                   "a broken state rests");
        Test_Check(R_HeldWeaponLightProfile(hammer, hammer->attack_state_first) == &hammer->view_swing &&
                       R_HeldWeaponLightProfile(hammer, hammer->attack_state_last) == &hammer->view_swing,
                   "both ends of the swing");
    }
    Test_Check(!R_HeldWeaponLightProfile(NULL, 3), "no weapon");
    for (unsigned kind = 0; kind < R_WORLD_LIGHT_KIND_COUNT; ++kind)
        Test_Check(R_WorldLightProfileFor(kind) != NULL, "every kind has a profile");
    Test_Check(!R_WorldLightProfileFor(R_WORLD_LIGHT_KIND_COUNT) && !R_WorldLightProfileFor(UINT_MAX),
               "outside the kinds");
}

static void test_flare_decay(void) {
    static const float unusable[][2] = {{NAN, 100.0f},      {1.0f, NAN},   {INFINITY, 100.0f}, {1.0f, INFINITY},
                                        {-INFINITY, 100.0f}, {5.0f, 0.0f}, {5.0f, -984.0f},    {5.0f, 1.0f},
                                        {-FLT_MAX, 100.0f},  {0.0f, FLT_MAX}};
    float strength = 0.0f;
    float reach = 0.0f;
    for (unsigned i = 0; i < sizeof unusable / sizeof unusable[0]; ++i) {
        R_FlareLifetimeDecay(unusable[i][0], unusable[i][1], &strength, &reach);
        Test_Check(strength == 1.0f && reach == 1.0f, "an unusable or unstarted life is whole");
    }
    R_FlareLifetimeDecay(FLT_MAX, 2.0f, &strength, &reach);
    Test_Check(strength == 0.0f && reach == 0.25f, "long expired");
    float last_strength = 1.0f;
    float last_reach = 1.0f;
    for (unsigned i = 0; i <= 984u; ++i) {
        R_FlareLifetimeDecay((float)i, 984.0f, &strength, &reach);
        Test_Check(strength <= last_strength && reach <= last_reach, "a flare only fades");
        last_strength = strength;
        last_reach = reach;
    }
    Test_Check(last_strength == 0.0f && last_reach == 0.25f, "gone at the end");
    R_FlareLifetimeDecay(1.0f, 2.0f, NULL, &reach);
    R_FlareLifetimeDecay(1.0f, 2.0f, &strength, NULL);
    Test_Check(near_value(strength, 0.5f) && near_value(reach, 0.25f + 0.75f * sqrtf(0.5f)), "half a life");
}

int main(void) {
    test_broken_lights_are_refused();
    test_huge_values_clamp();
    test_full_light_pool_and_reuse();
    test_spark_saturation();
    test_camera_edges();
    test_casters();
    test_sources();
    test_settings_and_tail();
    test_lava_broken_polygons();
    test_lava_full_table_and_reuse();
    test_lava_light_profile();
    test_particle_tables();
    test_held_and_world_profiles();
    test_flare_decay();
    R_LightsReset();
    R_LavaReset();
    return 0;
}
