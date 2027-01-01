/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify how far a view shows: INFINITY with fog Off so AI sees across the full unfogged arena even on short-fog levels,
 * and with Original or Enhanced fog to the authentic distance where the fog hides a surface without stretching past far_clip.
 * The lighting mode never changes it. */
#include "renderer/r_fog_range.h"
#include "renderer/r_lights.h"
#include "renderer/r_public.h"
#include "test_check.h"

#include <math.h>

static constexpr float NEAR_CLIP = 16.0f;
static constexpr float FAR_CLIP = 4000.0f;
static constexpr float SHORT_FAR_CLIP = 600.0f; /* Turok 1 short-fog map farPlane */
static constexpr float FOG_START = 0.97f;
static constexpr float HIDDEN = 0.98f;

static float depth_fog(float distance, float far_clip) {
    const float depth = far_clip * (distance - NEAR_CLIP) / ((far_clip - NEAR_CLIP) * distance);
    return (depth - FOG_START) / (1.0f - FOG_START);
}

static float enhanced_curve(float t) {
    const float clamped = fminf(fmaxf(t, 0.0f), 1.0f);
    const float soft = clamped * clamped * (3.0f - 2.0f * clamped);
    return clamped + 0.65f * (soft - clamped);
}

/**
 * The range each fog level gives the cartridge fog of a view.
 */
static void test_cartridge_fog(void) {
    Test_Check(R_FogSetLevel(R_FOG_LEVEL_OFF), "Off");
    Test_Check(isinf(R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP)), "without fog sight spans the full arena");
    Test_Check(isinf(R_FogVisibleRange(0.85f, NEAR_CLIP, SHORT_FAR_CLIP)), "short-fog levels also see across the full arena when Off");

    Test_Check(R_FogSetLevel(R_FOG_LEVEL_LINEAR), "Original");
    const float linear = R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP);
    Test_Check(linear < FAR_CLIP && fabsf(depth_fog(linear, FAR_CLIP) - HIDDEN) < 1e-2f,
               "the original fog hides a surface before the far plane");

    Test_Check(R_FogSetLevel(R_FOG_LEVEL_ENHANCED), "Enhanced");
    const float enhanced = R_FogVisibleRange(FOG_START, NEAR_CLIP, FAR_CLIP);
    Test_Check(enhanced <= linear && enhanced < FAR_CLIP &&
                   fabsf(enhanced_curve(depth_fog(enhanced, FAR_CLIP)) - HIDDEN) < 1e-2f,
               "enhanced fog keeps the same authentic visible range and never stretches past original");
    const float short_enh = R_FogVisibleRange(0.85f, NEAR_CLIP, SHORT_FAR_CLIP);
    Test_Check(short_enh < SHORT_FAR_CLIP, "short-fog levels stay bounded under Enhanced");
}

/**
 * The range is one number for a fog level and a view, whichever lighting mode draws the picture.
 */
static void test_lighting_mode_changes_nothing(void) {
    static const float far_clips[] = {SHORT_FAR_CLIP, 1000.0f, FAR_CLIP, 1e6f};
    for (int fog = R_FOG_LEVEL_OFF; fog <= R_FOG_LEVEL_ENHANCED; ++fog) {
        Test_Check(R_FogSetLevel(fog), "a fog level");
        for (size_t view = 0; view < sizeof far_clips / sizeof *far_clips; ++view) {
            R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
            const float authentic = R_FogVisibleRange(FOG_START, NEAR_CLIP, far_clips[view]);
            R_LightsSetMode(R_LIGHT_MODE_DYNAMIC);
            Test_Check(R_FogVisibleRange(FOG_START, NEAR_CLIP, far_clips[view]) == authentic,
                       "both lighting modes give one range");
        }
    }
    R_LightsSetMode(R_LIGHT_MODE_AUTHENTIC);
    (void)R_FogSetLevel(R_FOG_LEVEL_OFF);
}

int main(void) {
    test_lighting_mode_changes_nothing();
    test_cartridge_fog();
    puts("test_r_fog_range: PASS");
    return EXIT_SUCCESS;
}
