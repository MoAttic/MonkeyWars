/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify per-frame dynamic light & shadow caster sidecar:
 * default enabled, toggleable off passthrough, 16-light priority cap, spark merging,
 * 4-caster nearest selection, worth ranking, per-light artistic shaping (falloff, wrap, spec),
 * in-place upgrade without double-lighting, pickup non-afterglow behavior, and the bounded red lava glow. */
#include "renderer/r_lava_lights.h"
#include "renderer/r_lights.h"

#include <math.h>
#include <stdio.h>

static int failures;
static int near_enough(float a, float b) { return fabsf(a - b) < 1e-3f; }
#define CHECK(cond) do { if (!(cond)) { (void)fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; } } while (0)

static void test_defaults_and_toggle(void)
{
    R_LightsReset();
    CHECK(R_LightsWeaponLighting() == 1 && R_LightsPropLighting() == 1);

    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){10.0f, 20.0f, 30.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsAdd(12.0f, 20.0f, 10.0f, 180.0f, 1.0f, 0.5f, 0.1f, 1.4f, R_LIGHT_ROCKET | R_LIGHT_SHADOW);
    R_LightsAddCaster(15.0f, 20.0f, 0.0f, 32.0f);
    R_LightsCommitFrame();

    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.weapon_lighting == 1 && snap.prop_lighting == 1);
    CHECK(snap.count == 1);
    CHECK(snap.caster_count == 1);
    CHECK(near_enough(snap.lights[0].falloff, R_LIGHT_FALLOFF_DEFAULT));
    CHECK(near_enough(snap.lights[0].wrap, R_LIGHT_WRAP_DEFAULT));
    CHECK(near_enough(snap.lights[0].spec_scale, R_LIGHT_SPEC_DEFAULT));

    /* A rocket is a weapon light: turning its switch off takes it out of the built frame at once. */
    R_LightsSetPropLighting(0);
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 1);
    R_LightsSetWeaponLighting(0);
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 0 && snap.weapon_lighting == 0 && snap.prop_lighting == 0);

    R_LightsSetWeaponLighting(1);
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 1);
    R_LightsReset();
}

/* Each of the three lighting switches and each shadow tier turns on its own, and leaves the others as they are. */
static void test_layers_switch_independently(void)
{
    static const unsigned weapon[] = {R_LIGHT_MUZZLE, R_LIGHT_SPARK, R_LIGHT_ROCKET, R_LIGHT_FLARE,
                                      R_LIGHT_MINE, R_LIGHT_MELEE | R_LIGHT_VIEWMODEL,
                                      R_LIGHT_WORLD | R_LIGHT_ROCKET | R_LIGHT_SHADOW};
    static const unsigned prop[] = {R_LIGHT_PICKUP, R_LIGHT_LAVA, R_LIGHT_WORLD | R_LIGHT_SHADOW};
    for (size_t i = 0; i < sizeof weapon / sizeof weapon[0]; ++i)
        CHECK(weapon[i] & R_LIGHT_WEAPON_KINDS);
    for (size_t i = 0; i < sizeof prop / sizeof prop[0]; ++i)
        CHECK(!(prop[i] & R_LIGHT_WEAPON_KINDS));

    for (unsigned bits = 0u; bits < 8u; ++bits) {
        const int level = (bits & 1u) != 0u, gun = (bits & 2u) != 0u, thing = (bits & 4u) != 0u;
        R_LightsReset();
        R_LightsSetMode(level ? R_LIGHT_MODE_DYNAMIC : R_LIGHT_MODE_AUTHENTIC);
        R_LightsSetWeaponLighting(gun);
        R_LightsSetPropLighting(thing);
        R_LightsBeginFrame();
        R_LightsAdd(0.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_MUZZLE);
        R_LightsAdd(500.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_PICKUP);
        R_LightsCommitFrame();
        R_LightFrame snap;
        R_LightsSnapshot(&snap);
        CHECK(snap.mode == (level ? R_LIGHT_MODE_DYNAMIC : R_LIGHT_MODE_AUTHENTIC));
        CHECK(snap.weapon_lighting == gun && snap.prop_lighting == thing);
        CHECK(snap.count == gun + thing);
        for (int tier = R_SHADOW_OFF; tier <= R_SHADOW_HIGH; ++tier) {
            R_LightsSetShadowQuality(tier);
            R_LightsSnapshot(&snap);
            CHECK(snap.shadow_quality == tier && snap.count == gun + thing);
            CHECK(snap.weapon_lighting == gun && snap.prop_lighting == thing);
        }
    }

    /* A switched off light takes no place in the frame's budget. */
    R_LightsReset();
    R_LightsSetWeaponLighting(0);
    R_LightsBeginFrame();
    for (int i = 0; i < R_MAX_DYNAMIC_LIGHTS; ++i)
        R_LightsAdd((float)i * 500.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_MUZZLE);
    R_LightsAdd(0.0f, 0.0f, 0.0f, 100.0f, 0.1f, 0.1f, 0.1f, 0.2f, R_LIGHT_PICKUP);
    R_LightsCommitFrame();
    R_LightsSetWeaponLighting(1);
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 1 && (snap.lights[0].flags & R_LIGHT_PICKUP));
    R_LightsReset();
}

static void test_spark_cluster_merge(void)
{
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    /* Five nearby bullet sparks at one wall impact should merge into one bright spark light. */
    for (int i = 0; i < 5; ++i) {
        R_LightsAdd(100.0f + (float)i * 3.0f, 50.0f, -80.0f, 120.0f,
                        1.0f, 0.7f, 0.25f, 0.6f, R_LIGHT_SPARK);
    }
    /* One distant bullet spark should stay separate. */
    R_LightsAdd(-200.0f, 50.0f, -80.0f, 120.0f, 0.4f, 0.8f, 1.0f, 0.7f, R_LIGHT_SPARK);
    R_LightsCommitFrame();

    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 2);
    CHECK(snap.lights[0].intensity > 0.9f);
}

static void test_capacity_and_priority(void)
{
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    for (int i = 0; i < 20; ++i) {
        R_LightsAdd(0.0f, 0.0f, -500.0f - (float)i * 20.0f, 100.0f,
                        0.4f, 0.4f, 0.4f, 0.2f, R_LIGHT_WORLD);
    }
    /* Close bright muzzle flash must displace a weak distant world light. */
    R_LightsAdd(0.0f, 0.0f, -20.0f, 230.0f, 1.0f, 0.75f, 0.35f, 1.6f, R_LIGHT_MUZZLE | R_LIGHT_SHADOW);
    /* Add 6 shadow casters: only the 4 closest to camera survive. */
    for (int i = 0; i < 6; ++i) {
        R_LightsAddCaster(0.0f, 0.0f, -100.0f * (float)(6 - i), 32.0f);
    }
    R_LightsCommitFrame();

    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == R_MAX_DYNAMIC_LIGHTS);
    int found_muzzle = 0;
    for (int i = 0; i < snap.count; ++i) {
        if (snap.lights[i].flags & R_LIGHT_MUZZLE) found_muzzle = 1;
    }
    CHECK(found_muzzle == 1);
    CHECK(snap.caster_count == R_MAX_SHADOW_CASTERS);
    for (int i = 0; i < snap.caster_count; ++i) {
        CHECK(fabsf(snap.casters[i].position[2]) <= 401.0f);
    }
}

static void test_menu_frame_clears_stale_lights(void)
{
    R_LightsReset();
    /* Gameplay frame commits a light and a shadow caster. */
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsAdd(0.0f, 0.0f, -50.0f, 120.0f, 1.0f, 0.5f, 0.2f, 1.0f, R_LIGHT_MUZZLE);
    R_LightsAddCaster(0.0f, 0.0f, -80.0f, 24.0f);
    R_LightsCommitFrame();
    /* Finishing a frame that already committed must preserve gameplay lights. */
    R_LightsFinishFrame();

    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 1 && snap.caster_count == 1);

    /* Menu frame runs begin_frame() without commit_frame() (no CAMERA.c): finish_frame() must
     * flush the empty build so stale gameplay lights cannot show over a menu. */
    R_LightsBeginFrame();
    R_LightsFinishFrame();
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 0 && snap.caster_count == 0);
}

/* The worth rule never reads a combat kind: two lights alike but for their flags are equal, and the nearer or stronger
 * one wins the last slot whichever it is. Only a level glow (lava) is discounted, in test_lava_yields_to_combat. */
static void test_worth_ignores_kind(void)
{
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    for (int i = 0; i < R_MAX_DYNAMIC_LIGHTS; ++i)
        R_LightsAdd(0.0f, 0.0f, -300.0f - (float)i * 50.0f, 100.0f, 0.5f, 0.5f, 0.5f, 0.5f, R_LIGHT_WORLD);
    /* A muzzle kind light as weak and as far as the weakest world light does not get the slot. */
    R_LightsAdd(0.0f, 0.0f, -1500.0f, 100.0f, 0.5f, 0.5f, 0.5f, 0.5f, R_LIGHT_MUZZLE);
    /* A rocket kind light only a little farther than the nearest, as strong, does. */
    R_LightsAdd(0.0f, 0.0f, -100.0f, 100.0f, 0.5f, 0.5f, 0.5f, 0.5f, R_LIGHT_ROCKET);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    int muzzle = 0, rocket = 0;
    for (int i = 0; i < snap.count; ++i) {
        muzzle += (snap.lights[i].flags & R_LIGHT_MUZZLE) != 0;
        rocket += (snap.lights[i].flags & R_LIGHT_ROCKET) != 0;
    }
    CHECK(snap.count == R_MAX_DYNAMIC_LIGHTS);
    CHECK(muzzle == 0);
    CHECK(rocket == 1);
}

/* Sparks merge by their own radius, and merged lights add in power. */
static void test_spark_merge_by_radius(void)
{
    R_LightsReset();
    R_LightsBeginFrame();
    /* Radius 100 boosted to 150: the merge reach is a quarter of it, 37.5. 30 apart merges, 45 apart does not. */
    R_LightsAdd(0.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_SPARK);
    R_LightsAdd(30.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_SPARK);
    R_LightsAdd(200.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_SPARK);
    R_LightsAdd(245.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, R_LIGHT_SPARK);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 3);
    /* Two lights of boosted intensity 1.5 add in power: sqrt(2) * 1.5. */
    CHECK(fabsf(snap.lights[0].intensity - 1.5f * sqrtf(2.0f)) < 1e-3f);
}

/* One body drawn twice is one caster, by the body's own size. */
static void test_caster_merge_by_radius(void)
{
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAddCaster(0.0f, 0.0f, 0.0f, 30.0f);
    R_LightsAddCaster(10.0f, 0.0f, 0.0f, 40.0f);
    R_LightsAddCaster(100.0f, 0.0f, 0.0f, 30.0f);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.caster_count == 2);
    CHECK(near_enough(snap.casters[0].radius, 40.0f));
}

static int near(float a, float b) { return fabsf(a - b) < 1e-3f; }

static void test_boost_scaling(void)
{
    float r = 200.0f, i = 1.0f;
    R_LightsBoost(&r, &i);
    CHECK(near(r, 300.0f) && near(i, 1.5f));

    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAdd(0.0f, 0.0f, -50.0f, 200.0f, 1.0f, 0.5f, 0.2f, 1.0f, R_LIGHT_ROCKET);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 1 && near(snap.lights[0].radius, 300.0f) && near(snap.lights[0].intensity, 1.5f));
    CHECK(near(snap.lights[0].color[0], 1.0f) && near(snap.lights[0].color[1], 0.5f));

    /* Off passes nothing, so the original look stays. */
    R_LightsSetWeaponLighting(0);
    R_LightsSetPropLighting(0);
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 0);
    R_LightsReset();
}

static void test_tail_frames(void)
{
    CHECK(R_LightsTailFrames(0) == 0);
    CHECK(R_LightsTailFrames(1) == 1);
    CHECK(R_LightsTailFrames(10) == 3);
    CHECK(R_LightsTailFrames(1000) == R_LIGHT_TAIL_MAX_FRAMES);
}

static void test_afterglow_extends_duration(void)
{
    R_LightsReset();
    R_LightFrame snap;
    /* A 10 frame muzzle flash holds for 3 more frames, fading, then ends: 1.3x duration. */
    for (int f = 0; f < 10; ++f) {
        R_LightsBeginFrame();
        R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
        R_LightsAdd(0.0f, 0.0f, -50.0f, 230.0f, 1.0f, 0.7f, 0.3f, 1.0f, R_LIGHT_MUZZLE);
        R_LightsCommitFrame();
    }
    float prev = 1e9f;
    int tail = 0;
    for (int f = 0; f < 6; ++f) {
        R_LightsBeginFrame();
        R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
        R_LightsCommitFrame();
        R_LightsSnapshot(&snap);
        if (snap.count == 0) break;
        CHECK(snap.count == 1 && snap.lights[0].intensity < prev && snap.lights[0].intensity < 1.5f);
        prev = snap.lights[0].intensity;
        ++tail;
    }
    CHECK(tail == 3);

    /* A menu frame drops any afterglow at once. */
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsAdd(0.0f, 0.0f, -50.0f, 230.0f, 1.0f, 0.7f, 0.3f, 1.0f, R_LIGHT_SPARK);
    R_LightsCommitFrame();
    R_LightsBeginFrame();
    R_LightsFinishFrame();
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 0);
}

static void test_extended_params_and_clamping(void)
{
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsAddEx(0.0f, 0.0f, -40.0f, 350.0f, 1.0f, 0.16f, 0.10f, 2.75f,
                       1.26f, 0.72f, 0.72f, R_LIGHT_MINE | R_LIGHT_SHADOW);
    /* Out-of-span values are clamped cleanly. */
    R_LightsAddEx(100.0f, 0.0f, -40.0f, 200.0f, 1.0f, 0.5f, 0.2f, 10.0f,
                       0.10f, 2.0f, 5.0f, R_LIGHT_FLARE);
    R_LightsCommitFrame();

    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 2);
    CHECK(near_enough(snap.lights[0].falloff, 1.26f));
    CHECK(near_enough(snap.lights[0].wrap, 0.72f));
    CHECK(near_enough(snap.lights[0].spec_scale, 0.72f));
    CHECK((snap.lights[0].flags & (R_LIGHT_MINE | R_LIGHT_SHADOW)) == (R_LIGHT_MINE | R_LIGHT_SHADOW));

    CHECK(near_enough(snap.lights[1].intensity, R_LIGHT_INTENSITY_MAX));
    CHECK(near_enough(snap.lights[1].falloff, R_LIGHT_FALLOFF_MIN));
    CHECK(near_enough(snap.lights[1].wrap, R_LIGHT_WRAP_MAX));
    CHECK(near_enough(snap.lights[1].spec_scale, R_LIGHT_SPEC_MAX));
    CHECK((snap.lights[1].flags & R_LIGHT_SHADOW) == 0);
}

static void test_upgrade_source_replaces_without_double_lighting(void)
{
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    /* Defs_SetupPointLights adds two pool lights a few units apart: a flare (node 0x80201000) and a mine
     * (node 0x80201020) stuck to the same wall. */
    R_LightsAddWorld(0x80201000u, 10.0f, 20.0f, -60.0f, 180.0f, 0.8f, 0.2f, 0.2f, 1.0f,
                          2.0f, 0.22f, 0.42f, R_LIGHT_WORLD | R_LIGHT_SHADOW);
    R_LightsAddWorld(0x80201020u, 14.0f, 20.0f, -60.0f, 160.0f, 0.9f, 0.3f, 0.1f, 1.0f,
                          2.0f, 0.22f, 0.42f, R_LIGHT_WORLD | R_LIGHT_SHADOW);
    /* The mine particle holds handle 0x80201020 and upgrades its own light even though the flare sits nearer to
     * the position it passes. */
    R_LightsUpgradeSource(0x80201020u, 10.5f, 20.0f, -60.0f, 355.0f, 1.0f, 0.16f, 0.10f, 2.78f,
                               1.26f, 0.72f, 0.72f, R_LIGHT_MINE | R_LIGHT_SHADOW);
    /* A handle with no light in the frame adds its profile at the particle. */
    R_LightsUpgradeSource(0x80201040u, -200.0f, 20.0f, -60.0f, 525.0f, 1.0f, 0.44f, 0.28f, 3.38f,
                               1.15f, 0.68f, 0.76f, R_LIGHT_FLARE | R_LIGHT_SHADOW);
    /* A zero handle matches no pool light, even one at the same spot. */
    R_LightsUpgradeSource(0u, 10.0f, 20.0f, -60.0f, 90.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                               2.0f, 0.22f, 0.42f, R_LIGHT_MUZZLE);
    R_LightsCommitFrame();

    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 4);
    CHECK(snap.lights[0].source == 0x80201000u);
    CHECK((snap.lights[0].flags & R_LIGHT_WORLD) != 0);
    CHECK(near_enough(snap.lights[0].radius, 180.0f * R_LIGHT_BOOST_RADIUS));
    CHECK(snap.lights[1].source == 0x80201020u);
    CHECK((snap.lights[1].flags & R_LIGHT_MINE) != 0);
    CHECK(near_enough(snap.lights[1].radius, 355.0f * R_LIGHT_BOOST_RADIUS));
    CHECK(near_enough(snap.lights[1].pos[0], 10.5f));
    CHECK(snap.lights[2].source == 0x80201040u);
    CHECK((snap.lights[2].flags & R_LIGHT_FLARE) != 0);
    CHECK(near_enough(snap.lights[2].wrap, 0.68f));
    CHECK(snap.lights[3].source == 0u);
    CHECK((snap.lights[3].flags & R_LIGHT_MUZZLE) != 0);
}

static void test_pickup_lights_have_no_phantom_afterglow(void)
{
    R_LightsReset();
    for (int f = 0; f < 5; ++f) {
        R_LightsBeginFrame();
        R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
        R_LightsAddEx(0.0f, 0.0f, -40.0f, 110.0f, 0.24f, 1.0f, 0.60f, 0.80f,
                           2.15f, 0.32f, 0.34f, R_LIGHT_PICKUP);
        R_LightsCommitFrame();
    }
    /* When picked up next frame, pickup glow disappears cleanly with zero lingering ghost. */
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsCommitFrame();

    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 0);
}

static void test_decayed_upgrade_removes_only_its_source(void)
{
    /* A flare that has decayed to zero intensity removes its own pool light and leaves its neighbour lit. */
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsAddWorld(0x80202000u, 10.0f, 20.0f, -60.0f, 240.0f, 0.54f, 1.0f, 0.28f, 1.5f,
                          1.40f, 0.50f, 0.60f, R_LIGHT_WORLD | R_LIGHT_SHADOW);
    R_LightsAddWorld(0x80202020u, 10.0f, 21.0f, -60.0f, 240.0f, 1.0f, 0.4f, 0.1f, 1.5f,
                          1.40f, 0.50f, 0.60f, R_LIGHT_WORLD | R_LIGHT_SHADOW);
    R_LightsUpgradeSource(0x80202020u, 10.0f, 21.0f, -60.0f, 85.0f, 0.54f, 1.0f, 0.28f, 0.0f,
                               1.38f, 0.54f, 0.62f, R_LIGHT_FLARE | R_LIGHT_SHADOW);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 1);
    CHECK(snap.lights[0].source == 0x80202000u);

    /* A sidecar light carries no source. */
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAddEx(0.0f, 0.0f, -40.0f, 110.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 0.22f, 0.42f, R_LIGHT_MUZZLE);
    R_LightsCommitFrame();
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 1);
    CHECK(snap.lights[0].source == 0u);
}

/* One flat lava quad (two triangles) of the given edge at height y. */
static void add_lava_quad(float x0, float z0, float edge, float y)
{
    const float a[3] = {x0, y, z0}, b[3] = {x0 + edge, y, z0}, c[3] = {x0 + edge, y, z0 + edge},
                d[3] = {x0, y, z0 + edge};
    R_LavaAddTriangle(a, b, c);
    R_LavaAddTriangle(a, c, d);
}

/* A lava pool of n x n quads of the given edge, its corner at (x0, z0). */
static void add_lava_pool(float x0, float z0, int n, float edge, float y)
{
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            add_lava_quad(x0 + (float)i * edge, z0 + (float)j * edge, edge, y);
}

static int count_flag(const R_LightFrame *f, unsigned flag)
{
    int n = 0;
    for (int i = 0; i < f->count; ++i)
        n += (f->lights[i].flags & flag) != 0;
    return n;
}

/* A large lava pool folds into a bounded set of clusters, and a camera standing over it takes no more than
 * R_LAVA_MAX_LIGHTS red lights, so lava never floods the frame. */
static void test_lava_clusters_and_budget(void)
{
    R_LightsReset();
    R_LavaScanBegin(0x1001u);
    add_lava_pool(-1280.0f, -1280.0f, 40, 64.0f, -40.0f); /* 2560 x 2560, 3200 triangles */
    R_LavaScanEnd();
    int clusters = 0;
    const R_LavaCluster *c = R_LavaClusters(&clusters);
    CHECK(R_LavaScannedTriangles() == 3200);
    CHECK(R_LavaMergedTriangles() == 0);
    CHECK(clusters > 1 && clusters <= R_LAVA_MAX_CLUSTERS);
    float total_area = 0.0f;
    for (int i = 0; i < clusters; ++i) {
        total_area += c[i].area;
        CHECK(c[i].extent > 0.0f && c[i].extent <= R_LAVA_CELL * 1.8f);
        CHECK(near_enough(c[i].pos[1], -40.0f));
    }
    CHECK(fabsf(total_area - 2560.0f * 2560.0f) < 1.0f);

    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 60.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    CHECK(R_LavaEmit(0.0f, 60.0f, 0.0f, 0.0f) == R_LAVA_MAX_LIGHTS);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == R_LAVA_MAX_LIGHTS);
    CHECK(count_flag(&snap, R_LIGHT_LAVA) == R_LAVA_MAX_LIGHTS);
    for (int i = 0; i < snap.count; ++i) {
        const R_DynamicLight *l = &snap.lights[i];
        /* A deep crimson red: red leads green by far, and green leads blue. */
        CHECK(l->color[0] > 0.95f && l->color[0] > 4.0f * l->color[1] && l->color[1] > l->color[2]);
        CHECK(l->intensity > 0.6f && l->intensity < 3.0f); /* tasteful, boosted */
        CHECK((l->flags & R_LIGHT_SHADOW) == 0);
        CHECK(l->wrap >= 0.40f && l->falloff < 2.0f); /* broad wash up walls and pillars */
        CHECK(l->pos[1] > -40.0f && l->pos[1] < 0.0f); /* just above the lava */
    }

    /* A pool wider than the cluster table still glows: the rest merges into the nearest cluster. */
    R_LavaScanBegin(0x1002u);
    add_lava_pool(-3200.0f, -3200.0f, 100, 64.0f, 0.0f);
    R_LavaScanEnd();
    R_LavaClusters(&clusters);
    CHECK(clusters == R_LAVA_MAX_CLUSTERS);
    CHECK(R_LavaMergedTriangles() > 0);
    CHECK(R_LavaScannedTriangles() == 20000);
    int picked[R_LAVA_MAX_LIGHTS];
    CHECK(R_LavaSelect(0.0f, 30.0f, 0.0f, picked) == R_LAVA_MAX_LIGHTS);
    R_LavaReset();
    R_LightsReset();
}

/* The camera takes the clusters nearest it, nearest first, and none out of reach. */
static void test_lava_selects_nearest_in_reach(void)
{
    R_LavaScanBegin(0x2001u);
    add_lava_quad(0.0f, 0.0f, 200.0f, 0.0f);         /* near pool */
    add_lava_quad(5000.0f, 0.0f, 200.0f, 0.0f);      /* far pool, another cell */
    add_lava_quad(-2000.0f, 3000.0f, 200.0f, 0.0f);  /* farther pool */
    R_LavaScanEnd();
    int clusters = 0;
    const R_LavaCluster *c = R_LavaClusters(&clusters);
    CHECK(clusters == 3);
    int picked[R_LAVA_MAX_LIGHTS];
    int n = R_LavaSelect(100.0f, 60.0f, 100.0f, picked);
    CHECK(n == 1); /* the far pools are out of their own reach */
    CHECK(n > 0 && c[picked[0]].pos[0] < 300.0f);
    n = R_LavaSelect(4800.0f, 60.0f, 100.0f, picked);
    CHECK(n == 1 && c[picked[0]].pos[0] > 4000.0f);
    CHECK(R_LavaSelect(20000.0f, 0.0f, 20000.0f, picked) == 0);
    CHECK(R_LavaSelect(NAN, 0.0f, 0.0f, picked) == 0);
    R_LavaReset();
}

/* Lava is the first light a full frame gives up: muzzle flashes, blasts and flares near it keep their slots. */
static void test_lava_yields_to_combat(void)
{
    R_LightsReset();
    R_LavaScanBegin(0x3001u);
    add_lava_pool(-1280.0f, -1280.0f, 40, 64.0f, 0.0f);
    R_LavaScanEnd();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 60.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    CHECK(R_LavaEmit(0.0f, 60.0f, 0.0f, 0.0f) == R_LAVA_MAX_LIGHTS);
    for (int i = 0; i < R_MAX_DYNAMIC_LIGHTS - R_LAVA_MAX_LIGHTS; ++i)
        R_LightsAdd(200.0f, 40.0f, -150.0f - (float)i * 30.0f, 160.0f, 0.8f, 0.6f, 0.4f, 1.0f,
                        R_LIGHT_WORLD | R_LIGHT_SHADOW);
    /* Three modest combat lights farther off than the lava arrive on a full frame. At full worth the lava (right under
     * the camera) would outrank them, so only the level glow discount lets them in. */
    for (int i = 0; i < R_LAVA_MAX_LIGHTS; ++i)
        R_LightsAdd(-400.0f, 40.0f, -300.0f - (float)i * 80.0f, 200.0f, 1.0f, 0.7f, 0.3f, 1.2f,
                        R_LIGHT_MUZZLE | R_LIGHT_SHADOW);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == R_MAX_DYNAMIC_LIGHTS);
    CHECK(count_flag(&snap, R_LIGHT_MUZZLE) == R_LAVA_MAX_LIGHTS);
    CHECK(count_flag(&snap, R_LIGHT_WORLD) == R_MAX_DYNAMIC_LIGHTS - R_LAVA_MAX_LIGHTS);
    CHECK(count_flag(&snap, R_LIGHT_LAVA) == 0);

    /* With room to spare, the lava shines beside combat. */
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 60.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LavaEmit(0.0f, 60.0f, 0.0f, 0.0f);
    R_LightsAdd(-400.0f, 40.0f, -300.0f, 200.0f, 1.0f, 0.7f, 0.3f, 1.2f, R_LIGHT_MUZZLE | R_LIGHT_SHADOW);
    R_LightsCommitFrame();
    R_LightsSnapshot(&snap);
    CHECK(count_flag(&snap, R_LIGHT_LAVA) == R_LAVA_MAX_LIGHTS && count_flag(&snap, R_LIGHT_MUZZLE) == 1);
    R_LavaReset();
    R_LightsReset();
}

/* With prop lighting off the lava adds nothing and the frame stays empty. */
static void test_lava_off_in_one_to_one_mode(void)
{
    R_LightsReset();
    R_LavaScanBegin(0x4001u);
    add_lava_pool(0.0f, 0.0f, 8, 64.0f, 0.0f);
    R_LavaScanEnd();
    R_LightsSetPropLighting(0);
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 60.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    CHECK(R_LavaEmit(200.0f, 60.0f, 200.0f, 1.0f) == 0);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 0);
    R_LightsSetPropLighting(1);
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 60.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    CHECK(R_LavaEmit(200.0f, 60.0f, 200.0f, 1.0f) > 0);
    R_LightsCommitFrame();
    R_LightsSnapshot(&snap);
    CHECK(count_flag(&snap, R_LIGHT_LAVA) > 0);
    R_LavaReset();
    R_LightsReset();
}

/* A level is scanned once: the same key asks for nothing, a new level clears the old clusters, and a level with no
 * lava adds no light. Slivers and broken vertices add nothing. */
static void test_lava_scan_once_per_level(void)
{
    R_LavaReset();
    CHECK(R_LavaNeedsScan(0x5001u));
    R_LavaScanBegin(0x5001u);
    add_lava_quad(0.0f, 0.0f, 128.0f, 0.0f);
    const float a[3] = {0.0f, 0.0f, 0.0f}, b[3] = {0.0f, 0.0f, 0.0f}, c[3] = {1.0f, 0.0f, 0.0f};
    const float bad[3] = {NAN, 0.0f, 0.0f};
    R_LavaAddTriangle(a, b, c);   /* zero area */
    R_LavaAddTriangle(a, bad, c); /* not finite */
    R_LavaAddTriangle(NULL, b, c);
    R_LavaScanEnd();
    CHECK(R_LavaScannedTriangles() == 2);
    CHECK(!R_LavaNeedsScan(0x5001u));
    CHECK(R_LavaNeedsScan(0x5002u));
    R_LavaScanBegin(0x5002u);
    R_LavaScanEnd();
    int clusters = -1;
    R_LavaClusters(&clusters);
    CHECK(clusters == 0);
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 60.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    CHECK(R_LavaEmit(0.0f, 60.0f, 0.0f, 0.0f) == 0);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 0);
    R_LavaReset();
    R_LightsReset();
}

/* The glow breathes slowly and gently: within the breath of its mean, never still, and neighbours out of step. */
static void test_lava_breathing_is_gentle(void)
{
    const R_LavaCluster cluster = {{0.0f, 0.0f, 0.0f}, 448.0f * 448.0f, 300.0f};
    R_LavaLight l;
    float lo = 1e9f, hi = -1e9f, sum = 0.0f;
    const int steps = 600;
    for (int s = 0; s < steps; ++s) {
        R_LavaClusterLight(&cluster, 0, (float)s * 0.1f, &l);
        lo = fminf(lo, l.intensity);
        hi = fmaxf(hi, l.intensity);
        sum += l.intensity;
        CHECK(l.flags == R_LIGHT_LAVA);
        CHECK(l.radius >= 260.0f && l.radius <= 820.0f);
    }
    const float mean = sum / (float)steps;
    CHECK(hi > lo + 0.02f);
    CHECK(hi <= mean * 1.12f && lo >= mean * 0.88f);
    /* Two pools at the same moment do not pulse together. */
    R_LavaLight l0, l1;
    R_LavaClusterLight(&cluster, 0, 2.0f, &l0);
    R_LavaClusterLight(&cluster, 1, 2.0f, &l1);
    CHECK(fabsf(l0.intensity - l1.intensity) > 1e-3f);
    /* A larger pool glows a little stronger, within its cap. */
    const R_LavaCluster small = {{0.0f, 0.0f, 0.0f}, 64.0f * 64.0f, 45.0f};
    R_LavaLight ls, lb;
    R_LavaClusterLight(&small, 0, 0.0f, &ls);
    R_LavaClusterLight(&cluster, 0, 0.0f, &lb);
    CHECK(lb.intensity > ls.intensity && lb.intensity < 1.5f && lb.radius > ls.radius);
}

static void test_modes_and_shadow_quality(void)
{
    R_LightFrame snap;
    R_LightsReset();
    CHECK(R_LightsMode() == R_LIGHT_MODE_AUTHENTIC);
    CHECK(R_LightsShadowQuality() == R_SHADOW_OFF);
    CHECK(R_LightsBumpMaps() == 1);
    R_LightsSnapshot(&snap);
    CHECK(snap.mode == R_LIGHT_MODE_AUTHENTIC && snap.shadow_quality == R_SHADOW_OFF && snap.bump_maps == 1);

    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSetShadowQuality(R_SHADOW_HIGH);
    R_LightsSetBumpMaps(0);
    R_LightsSnapshot(&snap);
    CHECK(snap.mode == R_LIGHT_MODE_DYNAMIC && snap.shadow_quality == R_SHADOW_HIGH && snap.bump_maps == 0);
    /* The mode and the quality ride a snapshot with the weapon and prop lights off too. */
    R_LightsSetWeaponLighting(0);
    R_LightsSetPropLighting(0);
    R_LightsSnapshot(&snap);
    CHECK(snap.mode == R_LIGHT_MODE_DYNAMIC && snap.shadow_quality == R_SHADOW_HIGH);

    CHECK(R_LightsClampMode(-4) == R_LIGHT_MODE_AUTHENTIC);
    CHECK(R_LightsClampMode(9) == R_LIGHT_MODE_DYNAMIC);
    CHECK(R_LightsClampShadowQuality(-1) == R_SHADOW_OFF);
    CHECK(R_LightsClampShadowQuality(77) == R_SHADOW_HIGH);
    R_LightsSetMode(500);
    CHECK(R_LightsMode() == R_LIGHT_MODE_DYNAMIC);

    R_LightsReset();
    CHECK(R_LightsMode() == R_LIGHT_MODE_AUTHENTIC && R_LightsShadowQuality() == R_SHADOW_OFF);
    CHECK(R_LightsBumpMaps() == 1);
}

/* A rig caster joins the frame only with Level Lighting Dynamic and shadows on. */
static void test_rig_caster_needs_dynamic_and_shadows(void)
{
    static const struct {
        int mode, quality, casters;
    } rows[] = {{R_LIGHT_MODE_AUTHENTIC, R_SHADOW_LOW, 0},
                {R_LIGHT_MODE_DYNAMIC, R_SHADOW_OFF, 0},
                {R_LIGHT_MODE_DYNAMIC, R_SHADOW_LOW, 1}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        R_LightFrame snap;
        R_LightsReset();
        R_LightsSetMode(rows[i].mode);
        R_LightsSetShadowQuality(rows[i].quality);
        R_LightsBeginFrame();
        R_LightsAddRigCaster(1.0f, 2.0f, 3.0f, 32.0f);
        R_LightsCommitFrame();
        R_LightsSnapshot(&snap);
        CHECK(snap.caster_count == rows[i].casters);
    }
    R_LightsReset();
}

/* With the weapon and prop lights off, the rig's sun still gets the bodies that cast its shadows. */
static void test_rig_keeps_casters_with_other_lights_off(void)
{
    R_LightFrame snap;
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsAddCaster(1.0f, 2.0f, 3.0f, 20.0f);
    R_LightsCommitFrame();
    R_LightsSetWeaponLighting(0);
    R_LightsSetPropLighting(0);
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 0 && snap.caster_count == 1);
    R_LightsReset();
}

/* A NaN or infinite color, camera or vertex never reaches a frame, and huge coordinates add no lava. */
static void test_non_finite_input_is_refused(void)
{
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera((const float[3]){0.0f, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsSetCamera((const float[3]){NAN, 0.0f, 0.0f}, (const float[3]){0.0f, 0.0f, -1.0f});
    R_LightsSetCamera(NULL, NULL);
    R_LightsAdd(0.0f, 0.0f, -50.0f, 100.0f, NAN, 0.5f, 0.5f, 1.0f, R_LIGHT_WORLD);
    R_LightsAdd(0.0f, 0.0f, -50.0f, 100.0f, 0.5f, INFINITY, 0.5f, 1.0f, R_LIGHT_WORLD);
    R_LightsAdd(0.0f, 0.0f, -50.0f, 100.0f, 0.5f, 0.5f, -INFINITY, 1.0f, R_LIGHT_WORLD);
    R_LightsAdd(0.0f, 0.0f, -50.0f, 100.0f, 0.5f, 0.5f, 0.5f, NAN, R_LIGHT_WORLD);
    R_LightsAdd(0.0f, 0.0f, -50.0f, 100.0f, 0.5f, 0.5f, 0.5f, 1.0f, R_LIGHT_WORLD);
    R_LightsCommitFrame();
    R_LightFrame snap;
    R_LightsSnapshot(&snap);
    CHECK(snap.count == 1 && snap.has_camera && snap.camera_pos[0] == 0.0f);

    R_LavaScanBegin(0x6001u);
    const float a[3] = {0.0f, 0.0f, 0.0f}, b[3] = {3.0e30f, 0.0f, 0.0f}, c[3] = {0.0f, 0.0f, 3.0e30f};
    const float inf[3] = {INFINITY, 0.0f, 0.0f};
    R_LavaAddTriangle(a, b, c);
    R_LavaAddTriangle(a, inf, c);
    R_LavaScanEnd();
    int clusters = -1;
    R_LavaClusters(&clusters);
    CHECK(clusters == 0 && R_LavaScannedTriangles() == 0);
    int picked[R_LAVA_MAX_LIGHTS];
    CHECK(R_LavaSelect(0.0f, INFINITY, 0.0f, picked) == 0 && R_LavaSelect(0.0f, 0.0f, 0.0f, NULL) == 0);

    const R_LavaCluster pool = {{0.0f, 0.0f, 0.0f}, -1.0e9f, 100.0f};
    R_LavaLight light;
    R_LavaClusterLight(&pool, 0, 3.4e38f, &light);
    CHECK(isfinite(light.intensity) && light.intensity > 0.0f);
    R_LavaClusterLight(NULL, 0, 0.0f, &light);
    CHECK(light.intensity == 0.0f);
    R_LavaClusterLight(&pool, 0, 0.0f, NULL);
    const float first = R_LavaClock(), second = R_LavaClock();
    CHECK(first >= 0.0f && second >= first && second < 86400.0f);
    R_LavaReset();
    R_LightsReset();
}

/* The afterglow counts frames: at 37 Hz a light seen for one second holds the cap, as it does at 984 Hz, and every
 * ghost fades to nothing. */
static void test_afterglow_across_frame_rates(void)
{
    const int rates[] = {37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        R_LightsReset();
        for (int f = 0; f < rates[r]; ++f) {
            R_LightsBeginFrame();
            R_LightsAdd(0.0f, 0.0f, -50.0f, 230.0f, 1.0f, 0.7f, 0.3f, 1.0f, R_LIGHT_MUZZLE);
            R_LightsCommitFrame();
        }
        int tail = 0;
        R_LightFrame snap;
        for (int f = 0; f <= R_LIGHT_TAIL_MAX_FRAMES; ++f) {
            R_LightsBeginFrame();
            R_LightsCommitFrame();
            R_LightsSnapshot(&snap);
            tail += snap.count;
        }
        CHECK(tail == R_LightsTailFrames(rates[r]) && snap.count == 0);
    }
    R_LightsReset();
}

int main(void)
{
    test_non_finite_input_is_refused();
    test_afterglow_across_frame_rates();
    test_modes_and_shadow_quality();
    test_rig_caster_needs_dynamic_and_shadows();
    test_rig_keeps_casters_with_other_lights_off();
    test_layers_switch_independently();
    test_lava_clusters_and_budget();
    test_lava_selects_nearest_in_reach();
    test_lava_yields_to_combat();
    test_lava_off_in_one_to_one_mode();
    test_lava_scan_once_per_level();
    test_lava_breathing_is_gentle();
    test_boost_scaling();
    test_tail_frames();
    test_afterglow_extends_duration();
    test_defaults_and_toggle();
    test_spark_cluster_merge();
    test_capacity_and_priority();
    test_menu_frame_clears_stale_lights();
    test_worth_ignores_kind();
    test_spark_merge_by_radius();
    test_caster_merge_by_radius();
    test_extended_params_and_clamping();
    test_upgrade_source_replaces_without_double_lighting();
    test_pickup_lights_have_no_phantom_afterglow();
    test_decayed_upgrade_removes_only_its_source();
    if (failures) {
        (void)fprintf(stderr, "test_lights: %d failure(s)\n", failures);
        return 1;
    }
    (void)printf("test_lights: PASS\n");
    return 0;
}
