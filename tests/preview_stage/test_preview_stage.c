/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * The light and the spin of the 3D previews. The defects this guards against are a key light from below or from the wrong
 * side of the mirrored picture, a spin that depends on the rate of the ticks or the pictures, and an item that is placed
 * in another way than the pickups of a level.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "PORT/GAME_FAIL.H"
#include "PORT/PREVIEW_STAGE.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "WORLD/SPINNING_ITEM.H"

#include "../test_check.h"
#include "../test_matrix.h"

/** Degrees the spin turns and wobbles in a second. */
static constexpr double TURN = 150.0, WOBBLE = 300.0;
static constexpr double DEGREE = PREVIEW_FULL_TURN / 360.0;
static const PreviewSpinRate k_rate = {.turn = TURN * DEGREE, .wobble = WOBBLE * DEGREE};

static f32 s_yaw, s_scale[3], s_place[3];
static u8 s_color[4];
static int s_masks;

_Noreturn void G_Fatal(const char *format, ...) {
    Test_Check(false, format);
    abort();
}

void BuildYawMatrix(void *matrix, f32 yaw);
void BuildYawMatrix(void *matrix, f32 yaw) {
    memset(matrix, 0, 16 * sizeof(f32));
    s_yaw = yaw;
}
void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z);
void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z) {
    (void)matrix;
    s_scale[0] = x, s_scale[1] = y, s_scale[2] = z;
}
void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z);
void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z) {
    (void)matrix;
    s_place[0] = x, s_place[1] = y, s_place[2] = z;
}
void SwapMatrixUpForward(void *matrix);
void SwapMatrixUpForward(void *matrix) { (void)matrix; }
void Graphu64_ConvertMatrixToFixed(void *matrix, void *record);
void Graphu64_ConvertMatrixToFixed(void *matrix, void *record) {
    (void)matrix;
    (void)record;
}
s32 Graphu64_LimitVectorLength(void *vector, f32 longest);
s32 Graphu64_LimitVectorLength(void *vector, f32 longest) {
    (void)vector;
    (void)longest;
    return 0;
}
void Geometry_DrawSoftDisc(const void *matrix, const uint8_t color[4], bool depth_tested) {
    (void)matrix, (void)depth_tested;
    memcpy(s_color, color, sizeof s_color);
    ++s_masks;
}

/** The distance between two angles the short way round. */
static double apart(double a, double b) { return fabs(remainder(a - b, PREVIEW_FULL_TURN)); }

/** The key stands above, left and in front of the model as the viewer sees it. It is a neutral steel light, and a cool edge comes from
 * behind. */
static void check_light(void) {
    static const u8 ambient[3] = {62, 68, 79}, diffuse[3] = {186, 189, 194};
    const Shared_ParticleLighting *light = Preview_StageLight();
    /* The front of a model faces +z and the camera mirrors the picture, so its right in the picture is -x. */
    const float front = (float)light->direction[2] / 120.0f, up = (float)light->direction[1] / 120.0f;
    const float right = -(float)light->direction[0] / 120.0f;
    Test_Check(fabsf(front - 0.58f) < 0.01f && fabsf(up - 0.76f) < 0.01f && fabsf(right + 0.28f) < 0.01f,
               "the key comes from above at the left front");
    Test_Check(light->direction[0] == 34 && light->direction[1] == 92 && light->direction[2] == 70, "the direction bytes");
    Test_Check(memcmp(light->ambient, ambient, 3) == 0 && memcmp(light->ambientCopy, ambient, 3) == 0, "the cool fill");
    Test_Check(memcmp(light->diffuse, diffuse, 3) == 0 && memcmp(light->diffuseCopy, diffuse, 3) == 0, "the steel key");
    Test_Check(Preview_StageLight() == light, "every preview reads one record");
}

/** The light of a bay is the light of every preview with a second one behind the fighter, above and at the left of the picture. */
static void check_bay_light(void) {
    const Shared_ParticleLighting *light = Preview_StageLight(), *bay = Preview_BayLight();
    Test_Check(memcmp(bay->ambient, light->ambient, 3) == 0 && memcmp(bay->diffuse, light->diffuse, 3) == 0 &&
                   memcmp(bay->direction, light->direction, 3) == 0,
               "a bay keeps the light of the previews");
    Test_Check(light->rim > 0 && bay->rim > light->rim, "and has a stronger edge than a gun");
    Test_Check(bay->rimDirection[0] > 0 && bay->rimDirection[1] > 0 && bay->rimDirection[2] < 0, "from behind, above and the left");
}

/** An attack of a body keeps the key of every preview, so its highlights stay, with a fill twice as strong and the edge of a fighter. */
static void check_attack_light(void) {
    const Shared_ParticleLighting *light = Preview_StageLight(), *attack = Preview_AttackLight();
    Test_Check(memcmp(attack->diffuse, light->diffuse, 3) == 0 && memcmp(attack->direction, light->direction, 3) == 0 &&
                   memcmp(attack->rimDirection, light->rimDirection, 3) == 0,
               "an attack keeps the key and the way of the edge");
    for (int i = 0; i < 3; ++i) {
        Test_Check(attack->ambient[i] == 2 * light->ambient[i] && attack->ambientCopy[i] == attack->ambient[i],
                   "its fill is twice as strong");
    }
    Test_Check(attack->rim == Preview_BayLight()->rim && attack->rim > light->rim, "and its edge is that of a fighter");
    Test_Check(light->ambient[0] == 62, "the light of the others is left as it is");
}

/** Ticks of a rate stand after three seconds where one step of three seconds stands. */
static int check_ticks(const TestMatrixRate *rate, void *user) {
    PreviewSpinState state = {0};
    (void)user;
    const int hz = (int)rate->hz;
    for (int tick = 0; tick < 3 * hz; ++tick)
        Test_Check(preview_spin_step(&state, &k_rate, 1.0 / hz), "a tick steps");
    Test_Check(apart(state.turn, 3.0 * k_rate.turn) < 1e-8 && apart(state.wobble, 3.0 * k_rate.wobble) < 1e-8,
               "the spin does not depend on the tick rate");
    return 0;
}

/** Pictures at every rate over the built frames of the game turn evenly, over the wrap of the angle too. */
static int check_pictures(const TestMatrixRate *rate, void *user) {
    const double dt = 1.0 / 30.0;
    PreviewSpinState prev = {0}, curr = {0};
    (void)user;
    Test_Check(preview_spin_step(&curr, &k_rate, dt), "the first tick steps");
    int tick = 0;
    for (int picture = 0; picture < (int)rate->hz; ++picture) {
        const double now = (double)picture / (double)rate->hz;
        while (now >= (tick + 1) * dt) {
            ++tick;
            prev = curr;
            Test_Check(preview_spin_step(&curr, &k_rate, dt), "a tick steps");
        }
        PreviewSpinPose pose;
        Test_Check(preview_spin_sample(&prev, &curr, fmin(now / dt - tick, 1.0), &pose), "a picture samples");
        Test_Check(apart((double)pose.turn, now * k_rate.turn) < 1e-5, "the turn is even");
        Test_Check(fabs((double)pose.wave - sin(now * k_rate.wobble)) < 1e-5, "the wobble is even");
    }
    return 0;
}

/** What a spin refuses leaves its result alone. */
static void check_refusals(void) {
    PreviewSpinState state = {.turn = 1.0, .wobble = 2.0};
    PreviewSpinPose pose = {.turn = 5.0f, .wave = 6.0f};
    const PreviewSpinRate bad = {.turn = NAN};
    Test_Check(!preview_spin_step(&state, &k_rate, -0.1) && !preview_spin_step(&state, &k_rate, NAN) &&
                   !preview_spin_step(&state, &bad, 1.0) && !preview_spin_step(NULL, &k_rate, 1.0) &&
                   !preview_spin_step(&state, NULL, 1.0) && state.turn == 1.0 && state.wobble == 2.0,
               "a bad step is refused");
    Test_Check(!preview_spin_sample(&state, &state, 1.5, &pose) && !preview_spin_sample(NULL, &state, 0.5, &pose) &&
                   !preview_spin_sample(&state, NULL, 0.5, &pose) && !preview_spin_sample(&state, &state, 0.5, NULL) &&
                   pose.turn == 5.0f && pose.wave == 6.0f,
               "a bad sample is refused");
}

/** An item stands where it is told, and its shadow shrinks to nothing with its height. */
static void check_item(void) {
    char record[64];
    CVector3 place = {1.0f, 2.0f, 3.0f};
    Item_Place(record, &place, 4.0f, 0.5f, 0.35f);
    Test_Check(s_yaw == 0.5f && s_scale[0] == 0.35f && s_scale[2] == 0.35f, "the item turns and scales");
    Test_Check(s_place[0] == 1.0f && s_place[1] == 6.0f && s_place[2] == 3.0f && place.y == 2.0f, "the item floats over its place");
    float last = INFINITY;
    for (int height = 0; height < 100; height += 10) {
        Item_DrawShadow(place, 10.0f, (f32)height);
        Test_Check(s_scale[0] == s_scale[2] && s_scale[1] == 1.0f && s_scale[0] < last && s_scale[0] > 0.0f, "the shadow shrinks");
        last = s_scale[0];
    }
    Test_Check(s_masks == 10 && s_color[0] == 6 && s_color[1] == 8 && s_color[2] == 10, "the core of the shadow");
    Test_Check(s_color[3] >= 123 && s_color[3] <= 140, "the shadow is 0.48 to 0.55 dark");
    Item_DrawShadow(place, 10.0f, 101.0f);
    Test_Check(s_masks == 10, "a high item has no shadow");
    Item_DrawShadow(place, 10.0f, -5.0f);
    Test_Check(s_masks == 11 && s_scale[0] == 10.0f, "an item under its ground casts the full shadow");
    Item_DrawFloorPool(place, 24.0f);
    Test_Check(s_masks == 12 && s_scale[0] == 24.0f && s_color[0] == 24 && s_color[1] == 27 && s_color[2] == 32 && s_color[3] == 160,
               "the floor pool");
    Item_DrawFloorPool(place, -1.0f);
    Test_Check(s_masks == 12, "a pool with no room is not drawn");
}

int main(void) {
    check_light();
    check_bay_light();
    check_attack_light();
    Test_Check(TestMatrix_EachRate(check_ticks, NULL) == 0 && TestMatrix_EachRate(check_pictures, NULL) == 0, "every rate");
    check_refusals();
    const PreviewSpinPose pose = Preview_StageSpin(k_rate, 100.0);
    Test_Check(apart((double)pose.turn, 100.0 * k_rate.turn) < 1e-5, "the spin of the stage is the shared one");
    check_item();
    return 0;
}
