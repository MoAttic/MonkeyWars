/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame's lights under load: the fixed budget, finite extreme inputs, the afterglow at several
 * frame rates and NULL arguments. */
#include "renderer/r_lights.h"
#include "test_check.h"
#include <float.h>
#include <math.h>

static const float origin[3] = {0, 0, 0};
static const float forward[3] = {0, 0, -1};

static void add(float x, float radius, float intensity, unsigned flags) {
    R_LightsAdd(x, 0, 0, radius, 1, 1, 1, intensity, flags);
}

static void test_budget(void) {
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera(origin, forward);
    for (int i = 1023; i >= 0; --i)
        add((float)i * 100.0f, 50.0f, 1.0f, R_LIGHT_WORLD);
    R_LightsCommitFrame();
    R_LightFrame frame;
    R_LightsSnapshot(&frame);
    Test_Check(frame.count == R_MAX_DYNAMIC_LIGHTS, "a full frame holds the budget");
    for (int i = 0; i < frame.count; ++i)
        Test_Check(frame.lights[i].pos[0] < R_MAX_DYNAMIC_LIGHTS * 100.0f,
                   "the nearest lights are kept");
}

static void test_extremes(void) {
    R_LightsReset();
    R_LightsBeginFrame();
    const float far[3] = {FLT_MAX, -FLT_MAX, FLT_MAX};
    R_LightsSetCamera(origin, far);
    R_LightsAdd(FLT_MAX, -FLT_MAX, 0, FLT_MAX, FLT_MAX, 1, -FLT_MAX, FLT_MAX, R_LIGHT_WORLD);
    add(NAN, 50, 1, R_LIGHT_WORLD);
    add(0, INFINITY, 1, R_LIGHT_WORLD);
    add(0, 50, -FLT_MAX, R_LIGHT_WORLD);
    add(0, -FLT_MAX, 1, R_LIGHT_WORLD);
    R_LightsAddCaster(FLT_MAX, FLT_MAX, FLT_MAX, FLT_MAX);
    R_LightsAddCaster(0, 0, 0, NAN);
    R_LightsCommitFrame();
    R_LightFrame frame;
    R_LightsSnapshot(&frame);
    Test_Check(frame.count == 1 && frame.lights[0].radius == R_LIGHT_RADIUS_MAX &&
                   frame.lights[0].intensity == R_LIGHT_INTENSITY_MAX &&
                   frame.lights[0].color[0] == 1.0f && frame.lights[0].color[2] == 0.0f,
               "a huge finite light is clamped and a broken one is refused");
    Test_Check(frame.caster_count == 1 && frame.casters[0].radius == R_CASTER_RADIUS_MAX,
               "a huge caster is clamped");
    Test_Check(frame.camera_fwd[2] == -1.0f && frame.camera_fwd[0] == 0.0f,
               "an endless forward takes the default");
}

/* A light shown for one second at a frame rate fades for its tail and is then gone. */
static void test_afterglow(void) {
    static const int rates[] = {1, 37, 60, 984};
    static const int tails[] = {1, 12, 12, 12};
    for (int n = 0; n < 4; ++n) {
        R_LightsReset();
        R_LightFrame frame;
        for (int i = 0; i < rates[n]; ++i) {
            R_LightsBeginFrame();
            add(0, 50, 2, R_LIGHT_MUZZLE);
            R_LightsCommitFrame();
        }
        Test_Check(R_LightsTailFrames(rates[n]) == tails[n], "the tail of the age");
        float last = R_LIGHT_INTENSITY_MAX;
        for (int i = 0; i < tails[n]; ++i) {
            R_LightsBeginFrame();
            R_LightsCommitFrame();
            R_LightsSnapshot(&frame);
            Test_Check(frame.count == 1 && frame.lights[0].intensity < last &&
                           frame.lights[0].intensity > 0,
                       "each ghost is weaker");
            last = frame.lights[0].intensity;
        }
        R_LightsBeginFrame();
        R_LightsCommitFrame();
        R_LightsSnapshot(&frame);
        Test_Check(frame.count == 0, "the ghost ends");
    }
    Test_Check(R_LightsTailFrames(0) == 0 && R_LightsTailFrames(-1) == 0, "no age, no tail");
}

static void test_null_and_ranges(void) {
    R_LightsReset();
    R_LightsBeginFrame();
    R_LightsSetCamera(NULL, forward);
    R_LightsSetCamera(origin, NULL);
    R_LightsSnapshot(NULL);
    R_LightsBoost(NULL, NULL);
    R_LightsCommitFrame();
    R_LightFrame frame;
    R_LightsSnapshot(&frame);
    Test_Check(!frame.has_camera && frame.count == 0, "a NULL camera sets no camera");
    R_LightsSetMode(INT32_MAX);
    R_LightsSetShadowQuality(INT32_MIN);
    Test_Check(R_LightsMode() == R_LIGHT_MODE_DYNAMIC && R_LightsShadowQuality() == R_SHADOW_OFF,
               "settings clamp");
    R_LightsSetWeaponLighting(0);
    R_LightsSetPropLighting(0);
    R_LightsSnapshot(&frame);
    Test_Check(!frame.weapon_lighting && !frame.prop_lighting && frame.count == 0 && frame.mode == R_LIGHT_MODE_DYNAMIC,
               "off shows no light");
    R_LightsReset();
}

int main(void) {
    test_budget();
    test_extremes();
    test_afterglow();
    test_null_and_ranges();
    return 0;
}
