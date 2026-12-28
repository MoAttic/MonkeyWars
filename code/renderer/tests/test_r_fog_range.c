/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify how far a view shows: to its far plane with the fog Off, and with fog to the distance at which the fog the shader
 * draws there hides a surface, under both lighting modes. */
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
 * The range under the light of the cartridge.
 */
static void test_cartridge_light(void) {
    R_RigClear();
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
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
 * The range under the light and the atmosphere of a level.
 */
static void test_level_light(void) {
    static const R_Rig level = {.fog_near = 500.0f, .fog_far = 3000.0f};
    static const R_Rig clear = {0};
    R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
    R_RigSet(&level);
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "Original");
    Test_Check(close_to(R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP), 500.0f + HIDDEN * 2500.0f),
               "under dynamic light the fog of the level ends the view");
    Test_Check(R_FogVisibleRange(FOG_START, NEAR_CLIP, 1000.0f) == 1000.0f, "never past the far plane");
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF) && R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP) == FAR_CLIP, "Off draws none of it");

    R_RigSet(&clear);
    for (int fog = R_FOG_LEVEL_OFF; fog <= R_FOG_LEVEL_VOLUMETRIC; ++fog)
        Test_Check(R_FogSetLevel(fog) && R_FogVisibleRange(FOG_START, NEAR_CLIP, 1e6f) == 1e6f, "a level without an atmosphere has no fog");
    R_RigClear();
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    (void)R_FogSetLevel(R_FOG_LEVEL_OFF);
}

/**
 * Runs both.
 *
 * @return EXIT_SUCCESS, a failed check ends the run.
 */
int main(void) {
    test_cartridge_light();
    test_level_light();
    puts("test_r_fog_range: PASS");
    return EXIT_SUCCESS;
}
