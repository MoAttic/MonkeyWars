/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify how far a view shows: to its far plane with the fog Off, and with fog to the distance at which the fog the shader
 * draws there hides a surface. The lighting mode never changes it. */
#include "renderer/r_fog_range.h"
#include "renderer/r_lights.h"
#include "renderer/r_public.h"
#include "renderer/r_rig.h"
#include "test_check.h"

#include <math.h>

static constexpr float NEAR_CLIP = 16.0f;
static constexpr float FAR_CLIP = 4000.0f;
static constexpr float FOG_START = 0.97f;
static constexpr float HIDDEN = 0.98f;

/**
 * Tells whether two numbers agree to a thousandth.
 *
 * @param a A number.
 * @param b The other.
 * @return True when they do.
 */
static bool close_to(float a, float b) {
    return fabsf(a - b) <= 1e-3f * fabsf(b);
}

/**
 * Gives the fog the linear depth formula draws.
 *
 * @param distance The view distance.
 * @return The share of fog.
 */
static float depth_fog(float distance) {
    const float depth = FAR_CLIP * (distance - NEAR_CLIP) / ((FAR_CLIP - NEAR_CLIP) * distance);
    return (depth - FOG_START) / (1.0f - FOG_START);
}

/**
 * Gives the fog the volumetric formula draws at the height where it is thickest.
 *
 * @param distance The view distance.
 * @return The share of fog.
 */
static float smooth_fog(float distance) {
    const R_FogState submitted = {.enabled = true, .mode = R_FOG_LINEAR_DEPTH, .near_plane = FOG_START, .far_plane = 1.0f};
    return 1.0f - expf(-R_FogResolve(&submitted).near_plane * distance);
}

/**
 * The range in a level that states no atmosphere of its own.
 */
static void test_cartridge_fog(void) {
    R_RigClear();
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "Off");
    Test_Check(R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP) == FAR_CLIP, "without fog the far plane ends the view");

    Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "Original");
    const float linear = R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP);
    Test_Check(linear < FAR_CLIP && fabsf(depth_fog(linear) - HIDDEN) < 1e-2f, "the original fog hides a surface before the far plane");

    Test_Check(R_FogSetLevel(R_FOG_LEVEL_VOLUMETRIC), "Volumetric");
    Test_Check(R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP) == FAR_CLIP, "a near far plane ends the view before the haze does");
    const float smooth = R_FogVisibleRange(FOG_START, NEAR_CLIP, 100.0f * FAR_CLIP);
    Test_Check(smooth < 100.0f * FAR_CLIP && fabsf(smooth_fog(smooth) - HIDDEN) < 1e-3f, "the haze ends a view without a near far plane");
}

/**
 * The range in a level with an atmosphere: the nearer end of its fog and of the fog of the cartridge.
 */
static void test_level_fog(void) {
    static const R_Rig level = {.fog_near = 500.0f, .fog_far = 3000.0f};
    static const R_Rig distant = {.fog_near = 5000.0f, .fog_far = 30000.0f};
    static const R_Rig clear = {0};
    R_RigClear();
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "Original");
    const float cartridge = R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP);
    R_RigSet(&level);
    Test_Check(close_to(R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP), 500.0f + HIDDEN * 2500.0f),
               "the fog of the level ends the view before that of the cartridge");
    const float reach = R_FogVisibleRange(FOG_START, NEAR_CLIP, 1000.0f);
    Test_Check(reach > 900.0f && reach < 1000.0f, "before a near far plane the fog of the cartridge ends it");
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF) && R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP) == FAR_CLIP, "Off draws none of it");

    Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "Original");
    R_RigSet(&distant);
    Test_Check(R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP) == cartridge, "a thinner fog of the level does not");
    R_RigSet(&clear);
    Test_Check(R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP) == cartridge, "nor does a level without an atmosphere");
    R_RigClear();
    (void)R_FogSetLevel(R_FOG_LEVEL_OFF);
}

/**
 * The range is one number for a level, a fog level and a view, whichever lighting mode draws the picture.
 */
static void test_lighting_mode_changes_nothing(void) {
    static const R_Rig rigs[] = {{.fog_near = 500.0f, .fog_far = 3000.0f}, {.fog_near = 5000.0f, .fog_far = 30000.0f}, {0}};
    static const float far_clips[] = {1000.0f, FAR_CLIP, 1e6f};
    for (size_t rig = 0; rig <= sizeof rigs / sizeof *rigs; ++rig) {
        if (rig < sizeof rigs / sizeof *rigs)
            R_RigSet(&rigs[rig]);
        else
            R_RigClear();
        for (int fog = R_FOG_LEVEL_OFF; fog <= R_FOG_LEVEL_VOLUMETRIC; ++fog) {
            Test_Check(R_FogSetLevel(fog), "a fog level");
            for (size_t view = 0; view < sizeof far_clips / sizeof *far_clips; ++view) {
                R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
                const float authentic = R_FogVisibleRange(FOG_START, NEAR_CLIP, far_clips[view]);
                R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
                Test_Check(R_FogVisibleRange(FOG_START, NEAR_CLIP, far_clips[view]) == authentic,
                           "both lighting modes give one range");
            }
        }
    }
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    R_RigClear();
    (void)R_FogSetLevel(R_FOG_LEVEL_OFF);
}

/**
 * Runs all.
 *
 * @return EXIT_SUCCESS, a failed check ends the run.
 */
int main(void) {
    test_cartridge_fog();
    test_level_fog();
    test_lighting_mode_changes_nothing();
    puts("test_r_fog_range: PASS");
    return EXIT_SUCCESS;
}
