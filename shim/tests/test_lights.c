/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify per-frame dynamic light & shadow caster sidecar:
 * default enabled, toggleable off passthrough, 16-light priority cap, spark merging,
 * 4-caster nearest selection, worth ranking, per-light artistic shaping (falloff, wrap, spec),
 * in-place upgrade without double-lighting, pickup non-afterglow behavior, and the bounded red lava glow. */
#include "../gfx/n64c_lava_lights.h"
#include "../gfx/n64c_lights.h"

#include <math.h>
#include <stdio.h>

static int failures;
static int near_enough(float a, float b) { return fabsf(a - b) < 1e-3f; }
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; } } while (0)

static void test_defaults_and_toggle(void)
{
    n64c_lights_reset();
    CHECK(n64c_lights_enabled() == 1);

    n64c_lights_begin_frame();
    n64c_lights_set_camera(10.0f, 20.0f, 30.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add(12.0f, 20.0f, 10.0f, 180.0f, 1.0f, 0.5f, 0.1f, 1.4f, N64C_LIGHT_ROCKET | N64C_LIGHT_SHADOW);
    n64c_lights_add_caster(15.0f, 20.0f, 0.0f, 32.0f);
    n64c_lights_commit_frame();

    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.enabled == 1);
    CHECK(snap.count == 1);
    CHECK(snap.caster_count == 1);
    CHECK(near_enough(snap.lights[0].falloff, N64C_LIGHT_FALLOFF_DEFAULT));
    CHECK(near_enough(snap.lights[0].wrap, N64C_LIGHT_WRAP_DEFAULT));
    CHECK(near_enough(snap.lights[0].spec_scale, N64C_LIGHT_SPEC_DEFAULT));

    /* Turning r_dynamicLighting OFF suppresses lights & casters cleanly. */
    n64c_lights_set_enabled(0);
    CHECK(n64c_lights_enabled() == 0);
    n64c_lights_snapshot(&snap);
    CHECK(snap.enabled == 0);
    CHECK(snap.count == 0);
    CHECK(snap.caster_count == 0);

    n64c_lights_set_enabled(1);
    n64c_lights_snapshot(&snap);
    CHECK(snap.enabled == 1 && snap.count == 1);
}

static void test_spark_cluster_merge(void)
{
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    /* Five nearby bullet sparks at one wall impact should merge into one bright spark light. */
    for (int i = 0; i < 5; ++i) {
        n64c_lights_add(100.0f + (float)i * 3.0f, 50.0f, -80.0f, 120.0f,
                        1.0f, 0.7f, 0.25f, 0.6f, N64C_LIGHT_SPARK);
    }
    /* One distant bullet spark should stay separate. */
    n64c_lights_add(-200.0f, 50.0f, -80.0f, 120.0f, 0.4f, 0.8f, 1.0f, 0.7f, N64C_LIGHT_SPARK);
    n64c_lights_commit_frame();

    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 2);
    CHECK(snap.lights[0].intensity > 0.9f);
}

static void test_capacity_and_priority(void)
{
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    for (int i = 0; i < 20; ++i) {
        n64c_lights_add(0.0f, 0.0f, -500.0f - (float)i * 20.0f, 100.0f,
                        0.4f, 0.4f, 0.4f, 0.2f, N64C_LIGHT_WORLD);
    }
    /* Close bright muzzle flash must displace a weak distant world light. */
    n64c_lights_add(0.0f, 0.0f, -20.0f, 230.0f, 1.0f, 0.75f, 0.35f, 1.6f, N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW);
    /* Add 6 shadow casters: only the 4 closest to camera survive. */
    for (int i = 0; i < 6; ++i) {
        n64c_lights_add_caster(0.0f, 0.0f, -100.0f * (float)(6 - i), 32.0f);
    }
    n64c_lights_commit_frame();

    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == N64C_MAX_DYNAMIC_LIGHTS);
    int found_muzzle = 0;
    for (int i = 0; i < snap.count; ++i) {
        if (snap.lights[i].flags & N64C_LIGHT_MUZZLE) found_muzzle = 1;
    }
    CHECK(found_muzzle == 1);
    CHECK(snap.caster_count == N64C_MAX_SHADOW_CASTERS);
    for (int i = 0; i < snap.caster_count; ++i) {
        CHECK(fabsf(snap.casters[i].pos[2]) <= 401.0f);
    }
}

static void test_menu_frame_clears_stale_lights(void)
{
    n64c_lights_reset();
    /* Gameplay frame commits a light and a shadow caster. */
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add(0.0f, 0.0f, -50.0f, 120.0f, 1.0f, 0.5f, 0.2f, 1.0f, N64C_LIGHT_MUZZLE);
    n64c_lights_add_caster(0.0f, 0.0f, -80.0f, 24.0f);
    n64c_lights_commit_frame();
    /* Finishing a frame that already committed must preserve gameplay lights. */
    n64c_lights_finish_frame();

    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 1 && snap.caster_count == 1);

    /* Menu frame runs begin_frame() without commit_frame() (no CAMERA.c): finish_frame() must
     * flush the empty build so stale gameplay lights cannot show over a menu. */
    n64c_lights_begin_frame();
    n64c_lights_finish_frame();
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 0 && snap.caster_count == 0);
}

/* The worth rule never reads a combat kind: two lights alike but for their flags are equal, and the nearer or stronger
 * one wins the last slot whichever it is. Only a level glow (lava) is discounted, in test_lava_yields_to_combat. */
static void test_worth_ignores_kind(void)
{
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    for (int i = 0; i < N64C_MAX_DYNAMIC_LIGHTS; ++i)
        n64c_lights_add(0.0f, 0.0f, -300.0f - (float)i * 50.0f, 100.0f, 0.5f, 0.5f, 0.5f, 0.5f, N64C_LIGHT_WORLD);
    /* A muzzle kind light as weak and as far as the weakest world light does not get the slot. */
    n64c_lights_add(0.0f, 0.0f, -1500.0f, 100.0f, 0.5f, 0.5f, 0.5f, 0.5f, N64C_LIGHT_MUZZLE);
    /* A rocket kind light only a little farther than the nearest, as strong, does. */
    n64c_lights_add(0.0f, 0.0f, -100.0f, 100.0f, 0.5f, 0.5f, 0.5f, 0.5f, N64C_LIGHT_ROCKET);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    int muzzle = 0, rocket = 0;
    for (int i = 0; i < snap.count; ++i) {
        muzzle += (snap.lights[i].flags & N64C_LIGHT_MUZZLE) != 0;
        rocket += (snap.lights[i].flags & N64C_LIGHT_ROCKET) != 0;
    }
    CHECK(snap.count == N64C_MAX_DYNAMIC_LIGHTS);
    CHECK(muzzle == 0);
    CHECK(rocket == 1);
}

/* Sparks merge by their own radius, and merged lights add in power. */
static void test_spark_merge_by_radius(void)
{
    n64c_lights_reset();
    n64c_lights_begin_frame();
    /* Radius 100 boosted to 150: the merge reach is a quarter of it, 37.5. 30 apart merges, 45 apart does not. */
    n64c_lights_add(0.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, N64C_LIGHT_SPARK);
    n64c_lights_add(30.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, N64C_LIGHT_SPARK);
    n64c_lights_add(200.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, N64C_LIGHT_SPARK);
    n64c_lights_add(245.0f, 0.0f, 0.0f, 100.0f, 1.0f, 1.0f, 1.0f, 1.0f, N64C_LIGHT_SPARK);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 3);
    /* Two lights of boosted intensity 1.5 add in power: sqrt(2) * 1.5. */
    CHECK(fabsf(snap.lights[0].intensity - 1.5f * sqrtf(2.0f)) < 1e-3f);
}

/* One body drawn twice is one caster, by the body's own size. */
static void test_caster_merge_by_radius(void)
{
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_add_caster(0.0f, 0.0f, 0.0f, 30.0f);
    n64c_lights_add_caster(10.0f, 0.0f, 0.0f, 40.0f);
    n64c_lights_add_caster(100.0f, 0.0f, 0.0f, 30.0f);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.caster_count == 2);
    CHECK(near_enough(snap.casters[0].radius, 40.0f));
}

static int near(float a, float b) { return fabsf(a - b) < 1e-3f; }

static void test_boost_scaling(void)
{
    float r = 200.0f, i = 1.0f;
    n64c_lights_boost(&r, &i);
    CHECK(near(r, 300.0f) && near(i, 1.5f));

    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_add(0.0f, 0.0f, -50.0f, 200.0f, 1.0f, 0.5f, 0.2f, 1.0f, N64C_LIGHT_ROCKET);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 1 && near(snap.lights[0].radius, 300.0f) && near(snap.lights[0].intensity, 1.5f));
    CHECK(near(snap.lights[0].color[0], 1.0f) && near(snap.lights[0].color[1], 0.5f));

    /* Off passes nothing, so the original look stays. */
    n64c_lights_set_enabled(0);
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 0 && snap.enabled == 0);
}

static void test_tail_frames(void)
{
    CHECK(n64c_lights_tail_frames(0) == 0);
    CHECK(n64c_lights_tail_frames(1) == 1);
    CHECK(n64c_lights_tail_frames(10) == 3);
    CHECK(n64c_lights_tail_frames(1000) == N64C_LIGHT_TAIL_MAX_FRAMES);
}

static void test_afterglow_extends_duration(void)
{
    n64c_lights_reset();
    N64cLightFrame snap;
    /* A 10 frame muzzle flash holds for 3 more frames, fading, then ends: 1.3x duration. */
    for (int f = 0; f < 10; ++f) {
        n64c_lights_begin_frame();
        n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
        n64c_lights_add(0.0f, 0.0f, -50.0f, 230.0f, 1.0f, 0.7f, 0.3f, 1.0f, N64C_LIGHT_MUZZLE);
        n64c_lights_commit_frame();
    }
    float prev = 1e9f;
    int tail = 0;
    for (int f = 0; f < 6; ++f) {
        n64c_lights_begin_frame();
        n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
        n64c_lights_commit_frame();
        n64c_lights_snapshot(&snap);
        if (snap.count == 0) break;
        CHECK(snap.count == 1 && snap.lights[0].intensity < prev && snap.lights[0].intensity < 1.5f);
        prev = snap.lights[0].intensity;
        ++tail;
    }
    CHECK(tail == 3);

    /* A menu frame drops any afterglow at once. */
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add(0.0f, 0.0f, -50.0f, 230.0f, 1.0f, 0.7f, 0.3f, 1.0f, N64C_LIGHT_SPARK);
    n64c_lights_commit_frame();
    n64c_lights_begin_frame();
    n64c_lights_finish_frame();
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 0);
}

static void test_extended_params_and_clamping(void)
{
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add_ex(0.0f, 0.0f, -40.0f, 350.0f, 1.0f, 0.16f, 0.10f, 2.75f,
                       1.26f, 0.72f, 0.72f, N64C_LIGHT_MINE | N64C_LIGHT_SHADOW);
    /* Out-of-span values are clamped cleanly. */
    n64c_lights_add_ex(100.0f, 0.0f, -40.0f, 200.0f, 1.0f, 0.5f, 0.2f, 10.0f,
                       0.10f, 2.0f, 5.0f, N64C_LIGHT_FLARE);
    n64c_lights_commit_frame();

    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 2);
    CHECK(near_enough(snap.lights[0].falloff, 1.26f));
    CHECK(near_enough(snap.lights[0].wrap, 0.72f));
    CHECK(near_enough(snap.lights[0].spec_scale, 0.72f));
    CHECK((snap.lights[0].flags & (N64C_LIGHT_MINE | N64C_LIGHT_SHADOW)) == (N64C_LIGHT_MINE | N64C_LIGHT_SHADOW));

    CHECK(near_enough(snap.lights[1].intensity, N64C_LIGHT_INTENSITY_MAX));
    CHECK(near_enough(snap.lights[1].falloff, N64C_LIGHT_FALLOFF_MIN));
    CHECK(near_enough(snap.lights[1].wrap, N64C_LIGHT_WRAP_MAX));
    CHECK(near_enough(snap.lights[1].spec_scale, N64C_LIGHT_SPEC_MAX));
    CHECK((snap.lights[1].flags & N64C_LIGHT_SHADOW) == 0);
}

static void test_upgrade_source_replaces_without_double_lighting(void)
{
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    /* Defs_SetupPointLights adds two pool lights a few units apart: a flare (node 0x80201000) and a mine
     * (node 0x80201020) stuck to the same wall. */
    n64c_lights_add_world(0x80201000u, 10.0f, 20.0f, -60.0f, 180.0f, 0.8f, 0.2f, 0.2f, 1.0f,
                          2.0f, 0.22f, 0.42f, N64C_LIGHT_WORLD | N64C_LIGHT_SHADOW);
    n64c_lights_add_world(0x80201020u, 14.0f, 20.0f, -60.0f, 160.0f, 0.9f, 0.3f, 0.1f, 1.0f,
                          2.0f, 0.22f, 0.42f, N64C_LIGHT_WORLD | N64C_LIGHT_SHADOW);
    /* The mine particle holds handle 0x80201020 and upgrades its own light even though the flare sits nearer to
     * the position it passes. */
    n64c_lights_upgrade_source(0x80201020u, 10.5f, 20.0f, -60.0f, 355.0f, 1.0f, 0.16f, 0.10f, 2.78f,
                               1.26f, 0.72f, 0.72f, N64C_LIGHT_MINE | N64C_LIGHT_SHADOW);
    /* A handle with no light in the frame adds its profile at the particle. */
    n64c_lights_upgrade_source(0x80201040u, -200.0f, 20.0f, -60.0f, 525.0f, 1.0f, 0.44f, 0.28f, 3.38f,
                               1.15f, 0.68f, 0.76f, N64C_LIGHT_FLARE | N64C_LIGHT_SHADOW);
    /* A zero handle matches no pool light, even one at the same spot. */
    n64c_lights_upgrade_source(0u, 10.0f, 20.0f, -60.0f, 90.0f, 1.0f, 1.0f, 1.0f, 1.0f,
                               2.0f, 0.22f, 0.42f, N64C_LIGHT_MUZZLE);
    n64c_lights_commit_frame();

    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 4);
    CHECK(snap.lights[0].source == 0x80201000u);
    CHECK((snap.lights[0].flags & N64C_LIGHT_WORLD) != 0);
    CHECK(near_enough(snap.lights[0].radius, 180.0f * N64C_LIGHT_BOOST_RADIUS));
    CHECK(snap.lights[1].source == 0x80201020u);
    CHECK((snap.lights[1].flags & N64C_LIGHT_MINE) != 0);
    CHECK(near_enough(snap.lights[1].radius, 355.0f * N64C_LIGHT_BOOST_RADIUS));
    CHECK(near_enough(snap.lights[1].pos[0], 10.5f));
    CHECK(snap.lights[2].source == 0x80201040u);
    CHECK((snap.lights[2].flags & N64C_LIGHT_FLARE) != 0);
    CHECK(near_enough(snap.lights[2].wrap, 0.68f));
    CHECK(snap.lights[3].source == 0u);
    CHECK((snap.lights[3].flags & N64C_LIGHT_MUZZLE) != 0);
}

static void test_pickup_lights_have_no_phantom_afterglow(void)
{
    n64c_lights_reset();
    for (int f = 0; f < 5; ++f) {
        n64c_lights_begin_frame();
        n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
        n64c_lights_add_ex(0.0f, 0.0f, -40.0f, 110.0f, 0.24f, 1.0f, 0.60f, 0.80f,
                           2.15f, 0.32f, 0.34f, N64C_LIGHT_PICKUP);
        n64c_lights_commit_frame();
    }
    /* When picked up next frame, pickup glow disappears cleanly with zero lingering ghost. */
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_commit_frame();

    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 0);
}

static void test_decayed_upgrade_removes_only_its_source(void)
{
    /* A flare that has decayed to zero intensity removes its own pool light and leaves its neighbour lit. */
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lights_add_world(0x80202000u, 10.0f, 20.0f, -60.0f, 240.0f, 0.54f, 1.0f, 0.28f, 1.5f,
                          1.40f, 0.50f, 0.60f, N64C_LIGHT_WORLD | N64C_LIGHT_SHADOW);
    n64c_lights_add_world(0x80202020u, 10.0f, 21.0f, -60.0f, 240.0f, 1.0f, 0.4f, 0.1f, 1.5f,
                          1.40f, 0.50f, 0.60f, N64C_LIGHT_WORLD | N64C_LIGHT_SHADOW);
    n64c_lights_upgrade_source(0x80202020u, 10.0f, 21.0f, -60.0f, 85.0f, 0.54f, 1.0f, 0.28f, 0.0f,
                               1.38f, 0.54f, 0.62f, N64C_LIGHT_FLARE | N64C_LIGHT_SHADOW);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 1);
    CHECK(snap.lights[0].source == 0x80202000u);

    /* A sidecar light carries no source. */
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_add_ex(0.0f, 0.0f, -40.0f, 110.0f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 0.22f, 0.42f, N64C_LIGHT_MUZZLE);
    n64c_lights_commit_frame();
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 1);
    CHECK(snap.lights[0].source == 0u);
}

/* One flat lava quad (two triangles) of the given edge at height y. */
static void add_lava_quad(float x0, float z0, float edge, float y)
{
    const float a[3] = {x0, y, z0}, b[3] = {x0 + edge, y, z0}, c[3] = {x0 + edge, y, z0 + edge},
                d[3] = {x0, y, z0 + edge};
    n64c_lava_add_triangle(a, b, c);
    n64c_lava_add_triangle(a, c, d);
}

/* A lava pool of n x n quads of the given edge, its corner at (x0, z0). */
static void add_lava_pool(float x0, float z0, int n, float edge, float y)
{
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
            add_lava_quad(x0 + (float)i * edge, z0 + (float)j * edge, edge, y);
}

static int count_flag(const N64cLightFrame *f, unsigned flag)
{
    int n = 0;
    for (int i = 0; i < f->count; ++i)
        n += (f->lights[i].flags & flag) != 0;
    return n;
}

/* A large lava pool folds into a bounded set of clusters, and a camera standing over it takes no more than
 * N64C_LAVA_MAX_LIGHTS red lights, so lava never floods the frame. */
static void test_lava_clusters_and_budget(void)
{
    n64c_lights_reset();
    n64c_lava_scan_begin(0x1001u);
    add_lava_pool(-1280.0f, -1280.0f, 40, 64.0f, -40.0f); /* 2560 x 2560, 3200 triangles */
    n64c_lava_scan_end();
    int clusters = 0;
    const N64cLavaCluster *c = n64c_lava_clusters(&clusters);
    CHECK(n64c_lava_scanned_triangles() == 3200);
    CHECK(n64c_lava_merged_triangles() == 0);
    CHECK(clusters > 1 && clusters <= N64C_LAVA_MAX_CLUSTERS);
    float total_area = 0.0f;
    for (int i = 0; i < clusters; ++i) {
        total_area += c[i].area;
        CHECK(c[i].extent > 0.0f && c[i].extent <= N64C_LAVA_CELL * 1.8f);
        CHECK(near_enough(c[i].pos[1], -40.0f));
    }
    CHECK(fabsf(total_area - 2560.0f * 2560.0f) < 1.0f);

    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 60.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    CHECK(n64c_lava_emit(0.0f, 60.0f, 0.0f, 0.0f) == N64C_LAVA_MAX_LIGHTS);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == N64C_LAVA_MAX_LIGHTS);
    CHECK(count_flag(&snap, N64C_LIGHT_LAVA) == N64C_LAVA_MAX_LIGHTS);
    for (int i = 0; i < snap.count; ++i) {
        const N64cDynamicLight *l = &snap.lights[i];
        /* A deep crimson red: red leads green by far, and green leads blue. */
        CHECK(l->color[0] > 0.95f && l->color[0] > 4.0f * l->color[1] && l->color[1] > l->color[2]);
        CHECK(l->intensity > 0.6f && l->intensity < 3.0f); /* tasteful, boosted */
        CHECK((l->flags & N64C_LIGHT_SHADOW) == 0);
        CHECK(l->wrap >= 0.40f && l->falloff < 2.0f); /* broad wash up walls and pillars */
        CHECK(l->pos[1] > -40.0f && l->pos[1] < 0.0f); /* just above the lava */
    }

    /* A pool wider than the cluster table still glows: the rest merges into the nearest cluster. */
    n64c_lava_scan_begin(0x1002u);
    add_lava_pool(-3200.0f, -3200.0f, 100, 64.0f, 0.0f);
    n64c_lava_scan_end();
    n64c_lava_clusters(&clusters);
    CHECK(clusters == N64C_LAVA_MAX_CLUSTERS);
    CHECK(n64c_lava_merged_triangles() > 0);
    CHECK(n64c_lava_scanned_triangles() == 20000);
    int picked[N64C_LAVA_MAX_LIGHTS];
    CHECK(n64c_lava_select(0.0f, 30.0f, 0.0f, picked) == N64C_LAVA_MAX_LIGHTS);
    n64c_lava_reset();
    n64c_lights_reset();
}

/* The camera takes the clusters nearest it, nearest first, and none out of reach. */
static void test_lava_selects_nearest_in_reach(void)
{
    n64c_lava_scan_begin(0x2001u);
    add_lava_quad(0.0f, 0.0f, 200.0f, 0.0f);         /* near pool */
    add_lava_quad(5000.0f, 0.0f, 200.0f, 0.0f);      /* far pool, another cell */
    add_lava_quad(-2000.0f, 3000.0f, 200.0f, 0.0f);  /* farther pool */
    n64c_lava_scan_end();
    int clusters = 0;
    const N64cLavaCluster *c = n64c_lava_clusters(&clusters);
    CHECK(clusters == 3);
    int picked[N64C_LAVA_MAX_LIGHTS];
    int n = n64c_lava_select(100.0f, 60.0f, 100.0f, picked);
    CHECK(n == 1); /* the far pools are out of their own reach */
    CHECK(n > 0 && c[picked[0]].pos[0] < 300.0f);
    n = n64c_lava_select(4800.0f, 60.0f, 100.0f, picked);
    CHECK(n == 1 && c[picked[0]].pos[0] > 4000.0f);
    CHECK(n64c_lava_select(20000.0f, 0.0f, 20000.0f, picked) == 0);
    CHECK(n64c_lava_select(NAN, 0.0f, 0.0f, picked) == 0);
    n64c_lava_reset();
}

/* Lava is the first light a full frame gives up: muzzle flashes, blasts and flares near it keep their slots. */
static void test_lava_yields_to_combat(void)
{
    n64c_lights_reset();
    n64c_lava_scan_begin(0x3001u);
    add_lava_pool(-1280.0f, -1280.0f, 40, 64.0f, 0.0f);
    n64c_lava_scan_end();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 60.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    CHECK(n64c_lava_emit(0.0f, 60.0f, 0.0f, 0.0f) == N64C_LAVA_MAX_LIGHTS);
    for (int i = 0; i < N64C_MAX_DYNAMIC_LIGHTS - N64C_LAVA_MAX_LIGHTS; ++i)
        n64c_lights_add(200.0f, 40.0f, -150.0f - (float)i * 30.0f, 160.0f, 0.8f, 0.6f, 0.4f, 1.0f,
                        N64C_LIGHT_WORLD | N64C_LIGHT_SHADOW);
    /* Three modest combat lights farther off than the lava arrive on a full frame. At full worth the lava (right under
     * the camera) would outrank them, so only the level glow discount lets them in. */
    for (int i = 0; i < N64C_LAVA_MAX_LIGHTS; ++i)
        n64c_lights_add(-400.0f, 40.0f, -300.0f - (float)i * 80.0f, 200.0f, 1.0f, 0.7f, 0.3f, 1.2f,
                        N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == N64C_MAX_DYNAMIC_LIGHTS);
    CHECK(count_flag(&snap, N64C_LIGHT_MUZZLE) == N64C_LAVA_MAX_LIGHTS);
    CHECK(count_flag(&snap, N64C_LIGHT_WORLD) == N64C_MAX_DYNAMIC_LIGHTS - N64C_LAVA_MAX_LIGHTS);
    CHECK(count_flag(&snap, N64C_LIGHT_LAVA) == 0);

    /* With room to spare, the lava shines beside combat. */
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 60.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    n64c_lava_emit(0.0f, 60.0f, 0.0f, 0.0f);
    n64c_lights_add(-400.0f, 40.0f, -300.0f, 200.0f, 1.0f, 0.7f, 0.3f, 1.2f, N64C_LIGHT_MUZZLE | N64C_LIGHT_SHADOW);
    n64c_lights_commit_frame();
    n64c_lights_snapshot(&snap);
    CHECK(count_flag(&snap, N64C_LIGHT_LAVA) == N64C_LAVA_MAX_LIGHTS && count_flag(&snap, N64C_LIGHT_MUZZLE) == 1);
    n64c_lava_reset();
    n64c_lights_reset();
}

/* The 1:1 mode turns Dynamic Lighting off: the lava adds nothing and the frame stays empty. */
static void test_lava_off_in_one_to_one_mode(void)
{
    n64c_lights_reset();
    n64c_lava_scan_begin(0x4001u);
    add_lava_pool(0.0f, 0.0f, 8, 64.0f, 0.0f);
    n64c_lava_scan_end();
    n64c_lights_set_enabled(0);
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 60.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    CHECK(n64c_lava_emit(200.0f, 60.0f, 200.0f, 1.0f) == 0);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.enabled == 0 && snap.count == 0);
    n64c_lights_set_enabled(1);
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 60.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    CHECK(n64c_lava_emit(200.0f, 60.0f, 200.0f, 1.0f) > 0);
    n64c_lights_commit_frame();
    n64c_lights_snapshot(&snap);
    CHECK(snap.enabled == 1 && count_flag(&snap, N64C_LIGHT_LAVA) > 0);
    n64c_lava_reset();
    n64c_lights_reset();
}

/* A level is scanned once: the same key asks for nothing, a new level clears the old clusters, and a level with no
 * lava adds no light. Slivers and broken vertices add nothing. */
static void test_lava_scan_once_per_level(void)
{
    n64c_lava_reset();
    CHECK(n64c_lava_needs_scan(0x5001u));
    n64c_lava_scan_begin(0x5001u);
    add_lava_quad(0.0f, 0.0f, 128.0f, 0.0f);
    const float a[3] = {0.0f, 0.0f, 0.0f}, b[3] = {0.0f, 0.0f, 0.0f}, c[3] = {1.0f, 0.0f, 0.0f};
    const float bad[3] = {NAN, 0.0f, 0.0f};
    n64c_lava_add_triangle(a, b, c);   /* zero area */
    n64c_lava_add_triangle(a, bad, c); /* not finite */
    n64c_lava_add_triangle(NULL, b, c);
    n64c_lava_scan_end();
    CHECK(n64c_lava_scanned_triangles() == 2);
    CHECK(!n64c_lava_needs_scan(0x5001u));
    CHECK(n64c_lava_needs_scan(0x5002u));
    n64c_lava_scan_begin(0x5002u);
    n64c_lava_scan_end();
    int clusters = -1;
    n64c_lava_clusters(&clusters);
    CHECK(clusters == 0);
    n64c_lights_reset();
    n64c_lights_begin_frame();
    n64c_lights_set_camera(0.0f, 60.0f, 0.0f, 0.0f, 0.0f, -1.0f);
    CHECK(n64c_lava_emit(0.0f, 60.0f, 0.0f, 0.0f) == 0);
    n64c_lights_commit_frame();
    N64cLightFrame snap;
    n64c_lights_snapshot(&snap);
    CHECK(snap.count == 0);
    n64c_lava_reset();
    n64c_lights_reset();
}

/* The glow breathes slowly and gently: within the breath of its mean, never still, and neighbours out of step. */
static void test_lava_breathing_is_gentle(void)
{
    const N64cLavaCluster cluster = {{0.0f, 0.0f, 0.0f}, 448.0f * 448.0f, 300.0f};
    N64cLavaLight l;
    float lo = 1e9f, hi = -1e9f, sum = 0.0f;
    const int steps = 600;
    for (int s = 0; s < steps; ++s) {
        n64c_lava_light(&cluster, 0, (float)s * 0.1f, &l);
        lo = fminf(lo, l.intensity);
        hi = fmaxf(hi, l.intensity);
        sum += l.intensity;
        CHECK(l.flags == N64C_LIGHT_LAVA);
        CHECK(l.radius >= 260.0f && l.radius <= 820.0f);
    }
    const float mean = sum / (float)steps;
    CHECK(hi > lo + 0.02f);
    CHECK(hi <= mean * 1.12f && lo >= mean * 0.88f);
    /* Two pools at the same moment do not pulse together. */
    N64cLavaLight l0, l1;
    n64c_lava_light(&cluster, 0, 2.0f, &l0);
    n64c_lava_light(&cluster, 1, 2.0f, &l1);
    CHECK(fabsf(l0.intensity - l1.intensity) > 1e-3f);
    /* A larger pool glows a little stronger, within its cap. */
    const N64cLavaCluster small = {{0.0f, 0.0f, 0.0f}, 64.0f * 64.0f, 45.0f};
    N64cLavaLight ls, lb;
    n64c_lava_light(&small, 0, 0.0f, &ls);
    n64c_lava_light(&cluster, 0, 0.0f, &lb);
    CHECK(lb.intensity > ls.intensity && lb.intensity < 1.5f && lb.radius > ls.radius);
}

static void test_modes_and_shadow_quality(void)
{
    N64cLightFrame snap;
    n64c_lights_reset();
    CHECK(n64c_lights_mode() == N64C_LIGHT_MODE_HYBRID);
    CHECK(n64c_lights_shadow_quality() == N64C_SHADOW_OFF);
    n64c_lights_snapshot(&snap);
    CHECK(snap.mode == N64C_LIGHT_MODE_HYBRID && snap.shadow_quality == N64C_SHADOW_OFF);

    n64c_lights_set_mode(N64C_LIGHT_MODE_ENHANCED);
    n64c_lights_set_shadow_quality(N64C_SHADOW_HIGH);
    n64c_lights_snapshot(&snap);
    CHECK(snap.mode == N64C_LIGHT_MODE_ENHANCED && snap.shadow_quality == N64C_SHADOW_HIGH);
    /* The mode and the quality ride a snapshot of a switched off sidecar too. */
    n64c_lights_set_enabled(0);
    n64c_lights_snapshot(&snap);
    CHECK(snap.enabled == 0 && snap.mode == N64C_LIGHT_MODE_ENHANCED && snap.shadow_quality == N64C_SHADOW_HIGH);

    CHECK(n64c_lights_clamp_mode(-4) == N64C_LIGHT_MODE_CLASSIC);
    CHECK(n64c_lights_clamp_mode(9) == N64C_LIGHT_MODE_ENHANCED);
    CHECK(n64c_lights_clamp_shadow_quality(-1) == N64C_SHADOW_OFF);
    CHECK(n64c_lights_clamp_shadow_quality(77) == N64C_SHADOW_HIGH);
    n64c_lights_set_mode(500);
    CHECK(n64c_lights_mode() == N64C_LIGHT_MODE_ENHANCED);

    /* Classic shows no dynamic light whatever the switch says, and the switch still turns the others off. */
    CHECK(!n64c_lights_dynamic_active(1, N64C_LIGHT_MODE_CLASSIC));
    CHECK(n64c_lights_dynamic_active(1, N64C_LIGHT_MODE_HYBRID));
    CHECK(n64c_lights_dynamic_active(1, N64C_LIGHT_MODE_ENHANCED));
    CHECK(!n64c_lights_dynamic_active(0, N64C_LIGHT_MODE_HYBRID));

    n64c_lights_reset();
    CHECK(n64c_lights_mode() == N64C_LIGHT_MODE_HYBRID && n64c_lights_shadow_quality() == N64C_SHADOW_OFF);
}

int main(void)
{
    test_modes_and_shadow_quality();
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
        fprintf(stderr, "test_lights: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_lights: PASS\n");
    return 0;
}
