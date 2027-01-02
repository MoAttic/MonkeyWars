/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify the fade of a clear surface near the scene: the view distance a stored depth gives back under any eye and depth range,
 * the share that shows, how a wall cuts a puff of smoke, the range of a sprite and which passes make the scene depth. The test
 * builds the shader's own text as C. */
#include <math.h>
#include <stddef.h>

#include "renderer/r_draw.h"
#include "renderer/r_soft.h"
#include "sys/sys_gpu_depth.h"
#include "test_check.h"

/* The function of that name of a shader. */
static float ease(float low, float high, float value) {
    const float share = fminf(fmaxf((value - low) / (high - low), 0.0f), 1.0f);
    return share * share * (3.0f - 2.0f * share);
}
#define min(a, b) fminf((float)(a), (float)(b))
#define smoothstep(low, high, value) ease((float)(low), (float)(high), (value))
float soft_distance(float stored, float bend, float shift);
float soft_share(float scene, float surface, float per_unit);
#include "sys/shaders/soft_depth.glsl"
#undef min
#undef smoothstep

static constexpr float NEAR_AT = 16.0f, FAR_AT = 6000.0f;
static constexpr float METRE = (float)R_RIG_UNITS_PER_METRE;

/* A camera at a place of the level that looks down and to the side, with a clip depth of 0 to 1. */
static void look(float m[16], float yaw, float pitch, const float eye[3]) {
    const float right[3] = {cosf(yaw), 0.0f, -sinf(yaw)};
    const float ahead[3] = {-sinf(yaw) * cosf(pitch), sinf(pitch), -cosf(yaw) * cosf(pitch)};
    const float up[3] = {right[1] * ahead[2] - right[2] * ahead[1], right[2] * ahead[0] - right[0] * ahead[2],
                         right[0] * ahead[1] - right[1] * ahead[0]};
    const float bend = FAR_AT / (FAR_AT - NEAR_AT);
    float at[3] = {0};
    for (size_t k = 0; k < 3; ++k) {
        float *column = m + k * 4u;
        column[0] = right[k];
        column[1] = up[k] * 1.5f;
        column[2] = ahead[k] * bend;
        column[3] = ahead[k];
        at[0] -= right[k] * eye[k];
        at[1] -= up[k] * eye[k];
        at[2] -= ahead[k] * eye[k];
    }
    m[12] = at[0];
    m[13] = at[1] * 1.5f;
    m[14] = at[2] * bend - NEAR_AT * bend;
    m[15] = at[2];
}

/* The depth a buffer of 24 bits holds for a view distance. */
static float stored_at(float distance, float low, float high) {
    const float depth = FAR_AT * (distance - NEAR_AT) / ((FAR_AT - NEAR_AT) * distance);
    return roundf((low + (high - low) * depth) * 16777215.0f) / 16777215.0f;
}

static void check_distance(void) {
    static const float eyes[3][3] = {{0.0f, 0.0f, 0.0f}, {900.0f, 120.0f, -2500.0f}, {-4000.0f, 800.0f, 3000.0f}};
    static const float ranges[2][2] = {{0.0f, 1.0f}, {0.25f, 0.75f}};
    static const float seen[] = {20.0f, 100.0f, 400.0f, 1200.0f};
    for (int eye = 0; eye < 3; ++eye)
        for (int range = 0; range < 2; ++range) {
            R_Pass pass;
            float soft[4] = {0};
            R_PassInit(&pass);
            look(pass.projection.matrix, 0.7f * (float)eye, -0.3f * (float)eye, eyes[eye]);
            pass.viewport = (R_Viewport){.width = 1.0f, .height = 1.0f, .min_depth = ranges[range][0],
                                         .max_depth = ranges[range][1], .enabled = true};
            Sys_GpuSoftUniforms(soft, &pass, R_SOFT_SMOKE);
            Test_Check(fabsf(soft[0] * R_SOFT_SMOKE - 1.0f) < 1e-6f, "the range is there");
            for (size_t i = 0; i < sizeof seen / sizeof *seen; ++i) {
                const float got = soft_distance(stored_at(seen[i], ranges[range][0], ranges[range][1]), soft[1], soft[2]);
                Test_Check(fabsf(got - seen[i]) < 0.01f * METRE, "a stored depth gives its view distance within a centimetre");
            }
            Test_Check(soft_distance(ranges[range][1], soft[1], soft[2]) > 0.5f * FAR_AT, "nothing behind it is far away");
        }
}

static void check_no_fade(void) {
    R_Pass pass;
    float soft[4] = {0};
    R_PassInit(&pass);
    Sys_GpuSoftUniforms(soft, &pass, R_SOFT_SMOKE);
    Test_Check(soft[0] == 0.0f, "nothing fades without a perspective");
    look(pass.projection.matrix, 0.0f, 0.0f, (const float[3]){0});
    Sys_GpuSoftUniforms(soft, &pass, 0.0f);
    Test_Check(soft[0] == 0.0f && soft[1] == 0.0f && soft[2] == 0.0f, "a hard draw leaves the block alone");
}

static void check_share(void) {
    const float per_unit = 1.0f / R_SOFT_SMOKE;
    Test_Check(soft_share(500.0f, 500.0f, per_unit) == 0.0f && soft_share(400.0f, 500.0f, per_unit) == 0.0f,
               "nothing shows where it touches the scene or lies behind it");
    Test_Check(soft_share(500.0f + R_SOFT_SMOKE, 500.0f, per_unit) == 1.0f && soft_share(FAR_AT, 500.0f, per_unit) == 1.0f,
               "all of it shows from the range on");
    Test_Check(fabsf(soft_share(500.0f + 0.5f * R_SOFT_SMOKE, 500.0f, per_unit) - 0.5f) < 1e-3f, "half shows half way");
    /* A slanted wall cuts a puff that faces the eye: a pixel of the picture steps a centimetre nearer to the wall. */
    float last = 1.0f;
    for (int centimetre = 100; centimetre >= -100; --centimetre) {
        const float share = soft_share(500.0f + 0.01f * METRE * (float)centimetre, 500.0f, per_unit);
        Test_Check(share <= last && last - share < 0.025f, "no line where a wall cuts a puff");
        last = share;
    }
    Test_Check(last == 0.0f, "the wall hides the rest");
}

static void check_ranges(void) {
    Test_Check(R_SOFT_SMOKE >= 0.5f * METRE && R_SOFT_SMOKE <= METRE, "smoke fades over half a metre to a metre");
    Test_Check(R_SoftSmoke(0.96f * METRE) >= 0.5f * METRE && R_SoftSmoke(4.3f * METRE) == R_SOFT_SMOKE,
               "a blast fades so from its first puff on");
    /* Dust lies 0.4 metres before the wall it came from. */
    for (int tenths = 1; tenths <= 24; ++tenths) {
        const float soft = R_SoftSmoke(0.1f * (float)tenths * METRE);
        Test_Check(soft > 0.0f && soft_share(500.0f + 0.4f * METRE, 500.0f, 1.0f / soft) > 0.5f, "dust on a wall stays in sight");
    }
    Test_Check(R_SoftSprite(0.1f * METRE) == 0.0f && R_SoftSprite(0.5f * METRE) == 0.0f, "a spark on a wall stays");
    Test_Check(R_SoftSprite(METRE) == R_SOFT_SPRITE && R_SoftSprite(4.0f * METRE) == R_SOFT_SPRITE, "a fire has the whole fade");
    Test_Check(fabsf(R_SoftSprite(0.75f * METRE) - 0.25f * METRE) < 1e-3f, "the fade grows with the sprite");
}

/* What the passes of a small frame draw: a wall, smoke and what the hand holds. */
static void check_passes(void) {
    static const R_Material plain = {.texture_index = R_TEXTURE_NONE};
    static const R_Batch batches[2] = {{.index_count = 3}, {.index_count = 3, .draw_state_index = 1}};
    R_DrawState wall = R_DrawStateFromMaterial(&plain), clear[2] = {wall, wall};
    clear[1].depth_write = false;
    clear[1].soft = R_SOFT_SMOKE;
    R_Pass passes[5];
    for (int p = 0; p < 5; ++p) {
        R_PassInit(&passes[p]);
        passes[p].has_mesh = true;
        passes[p].mesh.materials = &plain;
        passes[p].mesh.batches = batches;
        passes[p].mesh.batch_count = 1;
        passes[p].draw_states = &wall;
        passes[p].draw_state_count = 1;
    }
    Test_Check(Sys_GpuSceneEnd(passes, 0, 5) == 0, "a frame with no soft draw makes no scene depth");
    passes[1].mesh.batch_count = 2;
    passes[1].draw_states = clear;
    passes[1].draw_state_count = 2;
    Test_Check(Sys_GpuPassSoft(&passes[1]) && !Sys_GpuPassSoft(&passes[0]), "the second batch of a pass is soft");
    Test_Check(Sys_GpuSceneEnd(passes, 0, 5) == 2, "the scene ends with the last soft pass");
    Test_Check(Sys_GpuSceneEnd(passes, 0, 1) == 0, "a soft pass of another target is not looked at");
    passes[3].clear_flags = R_CLEAR_DEPTH;
    passes[4] = passes[1];
    Test_Check(Sys_GpuSceneEnd(passes, 0, 5) == 2 && Sys_GpuSceneEnd(passes, 3, 5) == 5, "each depth clear starts a scene");
    size_t at = 0;
    Test_Check(Sys_GpuSceneNext(passes, &at, 5) == 2 && at == 0, "the first pass of a frame starts a scene");
    at = 1;
    Test_Check(Sys_GpuSceneNext(passes, &at, 5) == 5 && at == 3, "behind it a depth clear alone starts one");
    at = 0;
    Test_Check(Sys_GpuSceneNext(passes, &at, 1) == 1 && at == 1, "a scene ends with its target");
    /* The two scenes of a target of 100 by 80, over all of it, then side by side, then side by side by their scissors. */
    Test_Check(Sys_GpuScenesEnd(passes, 0, 5, 100, 80) == 3, "a scene over another one needs a picture of its own");
    Test_Check(Sys_GpuScenesEnd(passes, 3, 5, 100, 80) == 5, "alone it fits");
    for (int p = 0; p < 5; ++p)
        passes[p].viewport = (R_Viewport){.x = p < 3 ? 0.0f : 50.0f, .width = 50, .height = 80, .max_depth = 1, .enabled = true};
    Test_Check(Sys_GpuScenesEnd(passes, 0, 5, 100, 80) == 5, "the views of a split screen share a picture");
    passes[4].viewport.x = 49.5f;
    Test_Check(Sys_GpuScenesEnd(passes, 0, 5, 100, 80) == 3, "a view that touches a pixel of another one does not");
    for (int p = 0; p < 5; ++p) {
        passes[p].viewport = (R_Viewport){0};
        passes[p].scissor = (R_Scissor){.y = p < 3 ? 0 : 40, .width = 100, .height = 40, .enabled = true};
    }
    Test_Check(Sys_GpuScenesEnd(passes, 0, 5, 100, 80) == 5, "a scissor parts two scenes too");
    Test_Check(Sys_GpuBatchSolid(&wall) && !Sys_GpuBatchSolid(&clear[1]), "smoke is no surface of the scene");
    passes[2].held = true;
    Test_Check(Sys_GpuPassInScene(&passes[0]) && !Sys_GpuPassInScene(&passes[2]), "the weapon in the hand is no wall");
    passes[2] = (R_Pass){.clear_flags = R_CLEAR_ALL};
    Test_Check(!Sys_GpuPassInScene(&passes[2]) && !Sys_GpuPassSoft(&passes[2]), "a pass that only clears has no surface");
}

static void check_state(void) {
    R_DrawState state = R_DrawStateFromMaterial(nullptr), other = state;
    Test_Check(state.soft == 0.0f && R_ValidateDrawState(&state), "a draw is hard unless it asks");
    other.soft = R_SOFT_SMOKE;
    Test_Check(R_ValidateDrawState(&other) && !R_DrawStateEqual(&state, &other), "a soft draw is a state of its own");
    static const float wrong[] = {-1.0f, NAN, INFINITY};
    for (size_t i = 0; i < sizeof wrong / sizeof *wrong; ++i) {
        other.soft = wrong[i];
        Test_Check(!R_ValidateDrawState(&other), "a range that is no length is refused");
    }
}

int main(void) {
    check_distance();
    check_no_fade();
    check_share();
    check_ranges();
    check_passes();
    check_state();
    puts("test_soft_depth: PASS");
    return EXIT_SUCCESS;
}
