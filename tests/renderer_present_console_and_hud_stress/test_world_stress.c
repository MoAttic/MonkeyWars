/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile inputs for the world units: interpolation at display rates of 1, 37 and 984 Hz
 * with degenerate and extreme transforms, model registration and draws with broken geometry, and
 * light merging, budget and culling edges.
 */
#include "renderer/r_interp.h"
#include "renderer/r_lights.h"
#include "renderer/r_model.h"
#include "stress_platform.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { TARGET = 64, SIM_HZ = 30 };

static bool near_to(float a, float b, float tolerance) {
    return fabsf(a - b) <= tolerance;
}

static bool finite16(const float m[16]) {
    for (int i = 0; i < 16; ++i)
        if (!isfinite(m[i]))
            return false;
    return true;
}

static bool same16(const float a[16], const float b[16]) {
    for (int i = 0; i < 16; ++i)
        if (a[i] != b[i])
            return false;
    return true;
}

static void translation(float m[16], float x, float y, float z) {
    R_MatrixIdentity(m);
    m[12] = x;
    m[13] = y;
    m[14] = z;
}

/* A view projection of a camera at p that looks along -z. */
static void camera_at(float m[16], float px, float py, float pz) {
    const float qx = -1.2f, qy = 1.6f, qz = -1.002f, qw = -1.0f, qb = -20.0f;
    memset(m, 0, 16u * sizeof *m);
    m[0] = qx;
    m[5] = qy;
    m[10] = qz;
    m[11] = qw;
    m[12] = -px * qx;
    m[13] = -py * qy;
    m[14] = -pz * qz + qb;
    m[15] = -pz * qw;
}

static void interp_rates(void) {
    const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        R_InterpState *state = R_InterpCreate();
        Test_Check(state != NULL, "a state");
        const int rate = rates[r];
        int ticked = 0;
        float last_x = 0.0f;
        for (int frame = 0; frame <= rate * 2; ++frame) {
            const int64_t scaled = (int64_t)frame * SIM_HZ;
            const int tick = (int)(scaled / rate) + 1;
            const float alpha = (float)(scaled % rate) / (float)rate;
            while (ticked < tick) {
                ++ticked;
                R_InterpBeginTick(state);
                float m[16];
                translation(m, (float)ticked * 10.0f, 0.0f, 0.0f);
                R_InterpRecord(state, 1, R_INTERP_SIMPLE, 0, 0, 0x1000, m, 0);
            }
            R_InterpSample sample;
            Test_Check(R_InterpLookupOwner(state, 1, R_INTERP_SIMPLE, 0, &sample),
                       "the newest pose is held");
            float out[16];
            R_InterpEvalMatrix(sample.prev, sample.curr, alpha, sample.kind, out);
            Test_Check(finite16(out) && out[12] >= sample.prev[12] - 1e-3f &&
                           out[12] <= sample.curr[12] + 1e-3f,
                       "a picture lies between the two ticks");
            Test_Check(out[12] >= last_x - 1e-3f,
                       "motion never runs backwards at any display rate");
            last_x = out[12];
        }
        Test_Check(R_InterpTick(state) == (uint64_t)ticked, "one tick for each simulation step");
        R_InterpDestroy(state);
    }
}

static void interp_records(void) {
    R_InterpState *state = R_InterpCreate();
    Test_Check(state != NULL, "a state");
    float m[16];
    translation(m, 0.0f, 0.0f, 0.0f);
    R_InterpRecord(state, 0, R_INTERP_SIMPLE, 0, 0, 1, m, 0);
    R_InterpRecord(state, 1, R_INTERP_KIND_COUNT, 0, 0, 1, m, 0);
    R_InterpRecord(state, 1, UINT32_MAX, 0, 0, 1, m, 0);
    R_InterpRecord(state, 1, R_INTERP_SIMPLE, 0, 0, 1, NULL, 0);
    R_InterpRecord(NULL, 1, R_INTERP_SIMPLE, 0, 0, 1, m, 0);
    for (int i = 0; i < 16; ++i) {
        float bad[16];
        memcpy(bad, m, sizeof bad);
        bad[i] = i % 2 ? INFINITY : NAN;
        R_InterpRecord(state, 1, R_INTERP_SIMPLE, 0, 0, 1, bad, 0);
    }
    Test_Check(R_InterpBindingCount(state) == 0u && !R_InterpLookupAddr(state, 1, NULL) &&
                   !R_InterpLookupOwner(state, 1, R_INTERP_SIMPLE, 0, NULL),
               "a hostile record publishes nothing");

    /* The teleport limit is 2048 units, itself still a motion. */
    const float steps[] = {2048.0f, 2048.5f, FLT_MAX};
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; ++i) {
        const uint64_t owner = 10u + i;
        R_InterpBeginTick(state);
        translation(m, 0.0f, 0.0f, 0.0f);
        R_InterpRecord(state, owner, R_INTERP_SIMPLE, 0, 0, 0, m, 0);
        R_InterpBeginTick(state);
        translation(m, 0.0f, steps[i], 0.0f);
        R_InterpRecord(state, owner, R_INTERP_SIMPLE, 0, 0, 0, m, 0);
        R_InterpSample s;
        Test_Check(R_InterpLookupOwner(state, owner, R_INTERP_SIMPLE, 0, &s) &&
                       s.snapped == (i > 0),
                   "only a jump past the limit snaps");
    }

    R_InterpReset(state);
    translation(m, 1.0f, 0.0f, 0.0f);
    R_InterpBeginTick(state);
    R_InterpRecord(state, 5, R_INTERP_SIMPLE, 0, 0, 0x50, m, 0);
    R_InterpBeginTick(state);
    translation(m, 2.0f, 0.0f, 0.0f);
    R_InterpRecord(state, 5, R_INTERP_SIMPLE, 0, 0, 0x50, m, 0);
    translation(m, 3.0f, 0.0f, 0.0f);
    R_InterpRecord(state, 5, R_INTERP_SIMPLE, 0, 0, 0x50, m, 0);
    R_InterpSample s;
    Test_Check(R_InterpLookupAddr(state, 0x50, &s) && s.prev[12] == 1.0f && s.curr[12] == 3.0f &&
                   s.moved,
               "a second record of a tick keeps the earlier pose");
    const uint64_t tick = R_InterpTick(state);
    Test_Check(R_InterpLookupAddrAt(state, 0x50, tick, &s) && s.curr[12] == 3.0f &&
                   R_InterpLookupAddrAt(state, 0x50, tick - 1u, &s) && s.curr[12] == 1.0f &&
                   !R_InterpLookupAddrAt(state, 0x50, tick - 2u, &s) &&
                   !R_InterpLookupAddrAt(state, 0x50, tick + 1u, &s) &&
                   !R_InterpLookupAddrAt(state, 0x50, UINT64_MAX, &s),
               "a slot answers for this tick and the one before only");
    R_InterpCutOwner(state, 5);
    R_InterpCutOwner(state, 0);
    R_InterpBeginTick(state);
    translation(m, 4.0f, 0.0f, 0.0f);
    R_InterpRecord(state, 5, R_INTERP_SIMPLE, 0, 0, 0x50, m, 0);
    Test_Check(R_InterpLookupAddr(state, 0x50, &s) && s.snapped && s.prev[12] == 4.0f,
               "a cut owner snaps");
    for (uint64_t owner = 1; owner <= 4000u; ++owner)
        R_InterpCutOwner(state, owner * 3u);

    R_InterpReset(state);
    enum { OWNERS = 9000 };
    for (int pass = 0; pass < 3; ++pass) {
        R_InterpBeginTick(state);
        for (unsigned i = 0; i < OWNERS; ++i) {
            translation(m, (float)i, (float)pass, 0.0f);
            R_InterpRecord(state, (uint64_t)i + 1u, R_INTERP_ACTOR_BONE, i % 64u, 0,
                           (uintptr_t)(i + 1u) * 64u, m, 0);
        }
        Test_Check(R_InterpBindingCount(state) == OWNERS,
                   "every slot is bound through table growth");
        for (unsigned i = 0; i < OWNERS; ++i) {
            Test_Check(R_InterpLookupAddr(state, (uintptr_t)(i + 1u) * 64u, &s) &&
                           s.owner == (uint64_t)i + 1u && s.curr[12] == (float)i &&
                           s.snapped == (pass == 0),
                       "each slot finds its own track");
        }
    }
    for (int i = 0; i < 20; ++i)
        R_InterpBeginTick(state);
    for (unsigned i = 0; i < OWNERS; ++i) {
        translation(m, 0.0f, 0.0f, 0.0f);
        R_InterpRecord(state, (uint64_t)i + 100000u, R_INTERP_ACTOR_BONE, 0, 0, 0, m, 0);
    }
    Test_Check(R_InterpLookupOwner(state, 100000u + OWNERS - 1u, R_INTERP_ACTOR_BONE, 0, &s),
               "new owners are held");

    int32_t words[16];
    for (int i = 0; i < 16; ++i)
        words[i] = i < 8 ? INT32_MIN : -1;
    R_InterpRecordPackedFixed(state, 77, R_INTERP_SIMPLE, 0, 0, 0, words, 0);
    Test_Check(R_InterpLookupOwner(state, 77, R_INTERP_SIMPLE, 0, &s) && finite16(s.curr),
               "extreme packed words decode to finite values");
    R_InterpRecordPackedFixed(state, 78, R_INTERP_SIMPLE, 0, 0, 0, NULL, 0);
    Test_Check(!R_InterpLookupOwner(state, 78, R_INTERP_SIMPLE, 0, NULL),
               "no words record nothing");
    R_InterpDestroy(state);
    R_InterpDestroy(NULL);
}

static void interp_degenerate(void) {
    float shapes[8][16];
    for (int i = 0; i < 8; ++i)
        R_MatrixIdentity(shapes[i]);
    memset(shapes[1], 0, sizeof shapes[1]); /* collapsed */
    shapes[2][0] = -1.0f;                   /* mirrored */
    shapes[3][4] = 5.0f;                    /* sheared */
    shapes[4][0] = shapes[4][5] = shapes[4][10] = 1.0e30f;
    shapes[5][0] = shapes[5][5] = shapes[5][10] = 1.0e-40f;
    shapes[6][0] = shapes[6][5] = -1.0f; /* half a turn */
    translation(shapes[7], 1.0e37f, -1.0e37f, 1.0e37f);
    const float alphas[] = {-INFINITY,   -1.0f, -0.0f, 0.0f,     1.0e-40f, 0.5f,
                            0.99999994f, 1.0f,  2.0f,  INFINITY, NAN};
    for (int a = 0; a < 8; ++a)
        for (int b = 0; b < 8; ++b)
            for (uint32_t kind = 0; kind <= R_INTERP_KIND_COUNT; ++kind)
                for (size_t t = 0; t < sizeof alphas / sizeof alphas[0]; ++t) {
                    float out[16];
                    R_InterpEvalMatrix(shapes[a], shapes[b], alphas[t], kind, out);
                    Test_Check(finite16(out), "finite transforms blend to a finite transform");
                    if (!(alphas[t] > 0.0f))
                        Test_Check(same16(out, shapes[a]), "no alpha draws the earlier pose");
                    if (alphas[t] >= 1.0f)
                        Test_Check(same16(out, shapes[b]), "a full alpha draws the newer pose");
                }
    float out[16];
    R_InterpEvalMatrix(shapes[0], shapes[6], 0.5f, R_INTERP_SIMPLE, out);
    Test_Check(near_to(out[0] * out[0] + out[1] * out[1] + out[2] * out[2], 1.0f, 1e-4f) &&
                   near_to(out[0], 0.0f, 1e-4f),
               "half a turn blends through a quarter turn without shrinking");
    R_InterpEvalMatrix(NULL, shapes[0], 0.5f, R_INTERP_SIMPLE, out);
    R_InterpEvalMatrix(shapes[0], shapes[0], 0.5f, R_INTERP_SIMPLE, NULL);

    float a[16], b[16];
    camera_at(a, 100.0f, 0.0f, 0.0f);
    camera_at(b, 200.0f, 0.0f, 0.0f);
    R_InterpEvalMatrix(a, b, 0.5f, R_INTERP_CAMERA_PROJ, out);
    Test_Check(near_to(out[12], 180.0f, 1e-2f), "a camera blends its world position");
    R_InterpState *state = R_InterpCreate();
    Test_Check(state != NULL, "a state");
    R_InterpBeginTick(state);
    R_InterpRecord(state, 1, R_INTERP_CAMERA_PROJ, 0, 0, 0, a, 0);
    R_InterpBeginTick(state);
    camera_at(b, 5000.0f, 0.0f, 0.0f);
    R_InterpRecord(state, 1, R_INTERP_CAMERA_PROJ, 0, 0, 0, b, 0);
    R_InterpSample s;
    Test_Check(R_InterpLookupOwner(state, 1, R_INTERP_CAMERA_PROJ, 0, &s) && s.snapped &&
                   R_InterpActiveCameraCount(state) == 1u,
               "a shot cut snaps the camera");
    R_InterpDestroy(state);

    Test_Check(R_InterpApplyViewTurn(a, 0.0f, 0.0f, out) && near_to(out[12], a[12], 1e-2f),
               "no turn keeps the view");
    Test_Check(R_InterpApplyViewTurn(a, 1.0e30f, -1.0e30f, out) && finite16(out),
               "a huge angle wraps");
    Test_Check(!R_InterpApplyViewTurn(a, NAN, 0.0f, out) && same16(out, a) &&
                   !R_InterpApplyViewTurn(a, 0.0f, INFINITY, out) && same16(out, a),
               "a hostile angle copies the view");
    for (int i = 0; i < 6; ++i)
        Test_Check(!R_InterpApplyViewTurn(shapes[i == 0 ? 1 : 0], 0.1f, 0.1f, out),
                   "no camera cannot turn");
    Test_Check(!R_InterpApplyViewTurn(NULL, 0.0f, 0.0f, out) &&
                   !R_InterpApplyViewTurn(a, 0.0f, 0.0f, NULL),
               "missing matrices are refused");
}

static void add_light(float x, float radius, float intensity, unsigned flags) {
    R_LightsAdd(x, 0.0f, 0.0f, radius, 1.0f, 1.0f, 1.0f, intensity, flags);
}

static R_LightFrame commit_frame(void) {
    R_LightFrame f;
    R_LightsCommitFrame();
    R_LightsSnapshot(&f);
    return f;
}

static void begin_lights(void) {
    R_LightsReset();
    R_LightsBeginFrame();
}

static void light_refusals(void) {
    begin_lights();
    for (size_t field = 0; field < 11; ++field) {
        const float bad[] = {NAN, INFINITY, -INFINITY};
        for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
            float v[11] = {0, 0, 0, 40, 1, 1, 1, 1, 2, 0.2f, 0.4f};
            v[field] = bad[i];
            R_LightsAddEx(v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7], v[8], v[9], v[10],
                          R_LIGHT_WORLD);
        }
    }
    add_light(0.0f, 1.0f, 1.0f, 0u);
    add_light(0.0f, -5.0f, 1.0f, 0u);
    add_light(0.0f, 40.0f, R_LIGHT_VISIBLE_STEP, 0u);
    add_light(0.0f, 40.0f, -1.0f, 0u);
    R_LightsAdd(0, 0, 0, 40, -1.0f, -1.0f, -1.0f, 1.0f, 0u);
    R_LightsAdd(0, 0, 0, 40, 0.0f, 0.0f, R_LIGHT_VISIBLE_STEP, 1.0f, 0u);
    Test_Check(commit_frame().count == 0, "hostile and invisible lights are dropped");

    begin_lights();
    R_LightsAddEx(0, 0, 0, nextafterf(1.0f, 2.0f), 9.0f, -9.0f, 9.0f, FLT_MAX / 2.0f, -9.0f, 9.0f,
                  9.0f, 0u);
    R_LightsAddEx(500.0f, 0, 0, FLT_MAX, 1, 1, 1, 1, 99.0f, -9.0f, -9.0f, 0u);
    const R_LightFrame f = commit_frame();
    Test_Check(
        f.count == 2 && f.lights[0].radius == R_LIGHT_RADIUS_MIN && f.lights[0].color[0] == 1.0f &&
            f.lights[0].color[1] == 0.0f && f.lights[0].intensity == R_LIGHT_INTENSITY_MAX &&
            f.lights[0].falloff == R_LIGHT_FALLOFF_MIN && f.lights[0].wrap == R_LIGHT_WRAP_MAX &&
            f.lights[0].spec_scale == R_LIGHT_SPEC_MAX,
        "values past a span clamp to it");
    Test_Check(
        f.lights[1].radius == R_LIGHT_RADIUS_MAX && f.lights[1].falloff == R_LIGHT_FALLOFF_MAX &&
            f.lights[1].wrap == R_LIGHT_WRAP_MIN && f.lights[1].spec_scale == R_LIGHT_SPEC_MIN,
        "a radius that overflows the boost clamps");
}

static void light_merging(void) {
    /* A radius of 40 is boosted to 60, so sparks merge up to 15 units apart, that distance
     * included. */
    begin_lights();
    add_light(0.0f, 40.0f, 2.0f, R_LIGHT_SPARK);
    add_light(15.0f, 40.0f, 2.0f, R_LIGHT_SPARK);
    R_LightFrame f = commit_frame();
    Test_Check(f.count == 1 && f.lights[0].pos[0] == 7.5f &&
                   near_to(f.lights[0].intensity, sqrtf(18.0f), 1e-4f),
               "sparks at the limit merge and add in power");
    begin_lights();
    add_light(0.0f, 40.0f, 2.0f, R_LIGHT_SPARK);
    add_light(nextafterf(15.0f, 16.0f), 40.0f, 2.0f, R_LIGHT_SPARK);
    add_light(0.0f, 40.0f, 2.0f, R_LIGHT_WORLD);
    add_light(0.0f, 40.0f, 2.0f, R_LIGHT_WORLD);
    Test_Check(commit_frame().count == 4, "past the limit and other kinds stay apart");
    begin_lights();
    for (int i = 0; i < 5000; ++i)
        add_light(0.0f, 40.0f, 4.0f, R_LIGHT_SPARK);
    f = commit_frame();
    Test_Check(f.count == 1 && f.lights[0].intensity == R_LIGHT_INTENSITY_MAX,
               "a spark storm stays one bounded light");
}

static void light_budget(void) {
    begin_lights();
    add_light(0.0f, 40.0f, 3.0f, R_LIGHT_LAVA);
    for (int i = 1; i < R_MAX_DYNAMIC_LIGHTS; ++i)
        add_light((float)i * 100.0f, 40.0f, 2.0f, R_LIGHT_WORLD);
    add_light(5000.0f, 40.0f, 1.0f, R_LIGHT_WORLD);
    R_LightFrame f = commit_frame();
    Test_Check(f.count == R_MAX_DYNAMIC_LIGHTS && f.lights[0].pos[0] == 5000.0f,
               "a level glow gives way first");

    begin_lights();
    const float eye[3] = {0.0f, 0.0f, 0.0f}, ahead[3] = {0.0f, 0.0f, -1.0f};
    R_LightsSetCamera(eye, ahead);
    for (int i = 0; i < R_MAX_DYNAMIC_LIGHTS; ++i)
        add_light(1.0e30f, 40.0f, 2.0f, R_LIGHT_WORLD);
    add_light(10.0f, 40.0f, 2.0f, R_LIGHT_WORLD);
    for (int i = 0; i < 100; ++i)
        add_light(FLT_MAX / 4.0f, 40.0f, 5.0f, R_LIGHT_WORLD);
    f = commit_frame();
    int near_lights = 0;
    for (int i = 0; i < f.count && i < R_MAX_DYNAMIC_LIGHTS; ++i)
        near_lights += f.lights[i].pos[0] == 10.0f ? 1 : 0;
    Test_Check(f.count == R_MAX_DYNAMIC_LIGHTS && near_lights == 1,
               "a light at the camera outlasts far ones");
}

static void light_camera_and_casters(void) {
    begin_lights();
    const float nan_eye[3] = {NAN, 0.0f, 0.0f}, eye[3] = {0.0f, 0.0f, 0.0f};
    const float zero[3] = {0.0f, 0.0f, 0.0f}, huge[3] = {FLT_MAX, FLT_MAX, FLT_MAX};
    R_LightsSetCamera(nan_eye, zero);
    R_LightsSetCamera(NULL, zero);
    R_LightsSetCamera(eye, NULL);
    Test_Check(commit_frame().has_camera == 0, "a broken camera is not set");
    const float *const forwards[] = {zero, huge, nan_eye};
    for (size_t i = 0; i < 3; ++i) {
        begin_lights();
        R_LightsSetCamera(eye, forwards[i]);
        const R_LightFrame f = commit_frame();
        Test_Check(f.has_camera && f.camera_fwd[0] == 0.0f && f.camera_fwd[2] == -1.0f,
                   "a forward without a length looks down -z");
    }

    begin_lights();
    R_LightsAddCaster(0, 0, 0, nextafterf(4.0f, 0.0f));
    R_LightsAddCaster(NAN, 0, 0, 10);
    R_LightsAddCaster(0, INFINITY, 0, 10);
    R_LightsAddCaster(0, 0, 0, INFINITY);
    Test_Check(commit_frame().caster_count == 0, "hostile casters are dropped");
    begin_lights();
    R_LightsAddCaster(0, 0, 0, 10);
    R_LightsAddCaster(5.0f, 0, 0, 10); /* at half the radius: two bodies */
    R_LightsAddCaster(100.0f, 0, 0, 4);
    R_LightsAddCaster(102.0f, 0, 0, 1000.0f); /* one body, which takes the larger radius */
    R_LightFrame f = commit_frame();
    Test_Check(f.caster_count == 3 && f.casters[2].radius == R_CASTER_RADIUS_MAX,
               "casters merge strictly inside");

    begin_lights();
    for (int i = 1; i <= 6; ++i)
        R_LightsAddCaster((float)i * 100.0f, 0, 0, 10);
    f = commit_frame();
    Test_Check(f.caster_count == R_MAX_SHADOW_CASTERS && f.casters[3].position[0] == 400.0f,
               "without a camera the first four stay");
    begin_lights();
    R_LightsSetCamera(eye, zero);
    for (int i = 6; i >= 1; --i)
        R_LightsAddCaster((float)i * 100.0f, 0, 0, 10);
    R_LightsAddCaster(-400.0f, 0, 0, 10);
    f = commit_frame();
    float sum = 0.0f;
    for (int i = 0; i < f.caster_count && i < R_MAX_SHADOW_CASTERS; ++i)
        sum += f.casters[i].position[0];
    Test_Check(f.caster_count == R_MAX_SHADOW_CASTERS && sum == 1000.0f,
               "the nearest four stay, a tie changes none");
}

static void light_lifetimes(void) {
    Test_Check(R_LightsTailFrames(INT32_MIN) == 0 && R_LightsTailFrames(0) == 0 &&
                   R_LightsTailFrames(1) == 1 &&
                   R_LightsTailFrames(INT32_MAX) == R_LIGHT_TAIL_MAX_FRAMES,
               "the tail is bounded");
    R_LightsBoost(NULL, NULL);
    R_LightsSnapshot(NULL);
    R_LightsReset();
    for (int i = 0; i < 100; ++i) {
        R_LightsBeginFrame();
        add_light(0.0f, 40.0f, 2.0f, R_LIGHT_ROCKET);
        add_light(900.0f, 40.0f, 2.0f, R_LIGHT_PICKUP);
        R_LightsCommitFrame();
    }
    int ghosts = 0;
    for (int i = 0; i < 40; ++i) {
        R_LightsBeginFrame();
        const R_LightFrame f = commit_frame();
        Test_Check(f.count <= 1, "a pickup leaves no ghost");
        ghosts += f.count;
    }
    Test_Check(ghosts == R_LIGHT_TAIL_MAX_FRAMES,
               "an old light fades for the longest tail and no more");

    R_LightsReset();
    for (int i = 0; i < 300; ++i) {
        R_LightsBeginFrame();
        for (int k = 0; k < R_MAX_DYNAMIC_LIGHTS; ++k)
            add_light((float)(i * 1000 + k * 200), 40.0f, 2.0f, R_LIGHT_MUZZLE);
        Test_Check(commit_frame().count == R_MAX_DYNAMIC_LIGHTS,
                   "ghosts never push out live lights");
    }
    R_LightsBeginFrame();
    R_LightsFinishFrame();
    R_LightFrame f;
    R_LightsSnapshot(&f);
    Test_Check(f.count == 0, "a menu frame holds no afterglow");

    begin_lights();
    R_LightsUpgradeSource(0, 0, 0, 0, 40, 1, 1, 1, 1, 2, 0, 0, 0);
    R_LightsUpgradeSource(9, 0, 0, 0, 40, 1, 1, 1, 1, 2, 0, 0, 0);
    R_LightsUpgradeSource(9, 1, 0, 0, 40, 1, 1, 1, 1, 2, 0, 0, 0);
    R_LightsDropSource(0);
    R_LightsDropSource(UINTPTR_MAX);
    Test_Check(commit_frame().count >= 2, "a source is replaced in place");
    begin_lights();
    R_LightsAddWorld(9, 0, 0, 0, 40, 1, 1, 1, 1, 2, 0, 0, 0);
    R_LightsUpgradeSource(9, NAN, 0, 0, 40, 1, 1, 1, 1, 2, 0, 0, 0);
    Test_Check(commit_frame().count == 0, "a source that decays to nothing is removed");

    R_LightsSetEnabled(-5);
    R_LightsSetMode(INT32_MIN);
    R_LightsSetShadowQuality(INT32_MAX);
    Test_Check(R_LightsEnabled() == 1 && R_LightsMode() == R_LIGHT_MODE_CLASSIC &&
                   R_LightsShadowQuality() == R_SHADOW_HIGH && !R_LightsDynamicActive(1, -1),
               "settings clamp");
    R_LightsSetEnabled(0);
    R_LightsSnapshot(&f);
    Test_Check(f.enabled == 0 && f.count == 0 && f.shadow_quality == R_SHADOW_HIGH,
               "off shows nothing");
    R_LightsReset();
}

/* One triangle, or two when a test asks for six indices. */
typedef struct Mesh {
    R_Vertex vertices[4];
    float normals[4][3];
    uint16_t indices[6];
    uint16_t bones[4];
    Pack_ModelPart part;
    R_MaterialDef material;
    Pack_Model model;
} Mesh;

static void mesh_init(Mesh *m, uint32_t flags) {
    *m = (Mesh){0};
    const float corner[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    for (int i = 0; i < 4; ++i) {
        m->vertices[i].position[0] = corner[i][0] * 10.0f;
        m->vertices[i].position[1] = corner[i][1] * 10.0f;
        for (int k = 0; k < 4; ++k)
            m->vertices[i].color[k] = 1.0f;
        m->normals[i][2] = 1.0f;
    }
    const uint16_t index[6] = {0, 1, 2, 1, 3, 2};
    memcpy(m->indices, index, sizeof index);
    m->part = (Pack_ModelPart){.index_count = 6, .flags = flags};
    m->model = (Pack_Model){.vertices = m->vertices,
                            .vertex_count = 4,
                            .indices = m->indices,
                            .index_count = 6,
                            .parts = &m->part,
                            .part_count = 1,
                            .materials = &m->material,
                            .material_count = 1};
}

static void model_refusals(void) {
    Mesh m;
    mesh_init(&m, 0);
    Pack_Model broken = m.model;
    broken.vertex_count = 0;
    Test_Check(R_ModelRegister(&broken) == R_MODEL_INVALID, "no vertices");
    broken = m.model;
    broken.index_count = 0;
    Test_Check(R_ModelRegister(&broken) == R_MODEL_INVALID, "no indices");
    broken = m.model;
    broken.part_count = 0;
    Test_Check(R_ModelRegister(&broken) == R_MODEL_INVALID, "no parts");
    broken = m.model;
    broken.material_count = 0;
    Test_Check(R_ModelRegister(&broken) == R_MODEL_INVALID, "no materials");
    const uint32_t firsts[] = {4u, 7u, UINT32_MAX};
    for (size_t i = 0; i < 3; ++i) {
        mesh_init(&m, 0);
        m.part.first_index = firsts[i];
        Test_Check(R_ModelRegister(&m.model) == R_MODEL_INVALID,
                   "a part that starts past its room");
    }
    const uint32_t counts[] = {0u, 1u, 4u, 9u, UINT32_MAX};
    for (size_t i = 0; i < 5; ++i) {
        mesh_init(&m, 0);
        m.part.index_count = counts[i];
        Test_Check(R_ModelRegister(&m.model) == R_MODEL_INVALID, "a part that is no triangle list");
    }
    mesh_init(&m, 0);
    m.part.material = 1;
    Test_Check(R_ModelRegister(&m.model) == R_MODEL_INVALID, "a material past the table");
    mesh_init(&m, 0);
    m.vertices[3].position[1] = NAN;
    Test_Check(R_ModelRegister(&m.model) == R_MODEL_INVALID, "a position that is no number");
    mesh_init(&m, 0);
    m.vertices[0].uv[0] = INFINITY;
    Test_Check(R_ModelRegister(&m.model) == R_MODEL_INVALID, "an infinite texture coordinate");
    mesh_init(&m, 0);
    m.model.vertex_bones = m.bones;
    Test_Check(R_ModelRegister(&m.model) == R_MODEL_INVALID, "vertex bones with no skeleton");
    m.model.bone_count = 2;
    m.bones[2] = 2;
    Test_Check(R_ModelRegister(&m.model) == R_MODEL_INVALID, "a vertex bone past the skeleton");
    mesh_init(&m, 0);
    m.material.alpha_cutoff = NAN;
    Test_Check(R_ModelRegister(&m.model) == R_MODEL_INVALID, "a cutoff that is no number");
}

static R_ModelState plain_state(void) {
    R_ModelState s = {0};
    s.view = (R_Viewport){0, 0, TARGET, TARGET, 0.0f, 1.0f, true};
    memset(s.prim, 255, sizeof s.prim);
    s.zbuffer = true;
    return s;
}

/* Draws the model once under world, with a light in the frame so the normals travel, and checks
 * what reaches it. */
static void draw_lit(R_ModelHandle model, const float world[16], const R_ModelState *state) {
    R_LightsReset();
    R_LightsBeginFrame();
    add_light(0.0f, 40.0f, 2.0f, R_LIGHT_WORLD);
    R_LightsCommitFrame();
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    Test_Check(R_ModelDrawStatic(model, world, state) == MOTECH_OK, "the model draws");
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK && packet.list.pass_count == 1u, "one pass");
    const R_Pass *pass = &packet.list.passes[0];
    Test_Check(pass->lit && pass->mesh.normals != NULL, "the pass is lit");
    for (size_t i = 0; i < pass->mesh.vertex_count; ++i) {
        const float *n = pass->mesh.normals[i];
        Test_Check(near_to(n[0] * n[0] + n[1] * n[1] + n[2] * n[2], 1.0f, 1e-3f),
                   "every normal is unit length");
        for (int k = 0; k < 4; ++k)
            Test_Check(isfinite(pass->mesh.vertices[i].color[k]), "every colour is finite");
    }
    R_FramePacketFree(&packet);
}

static void model_edges(void) {
    float identity[16], flat[16], mirror[16], far_off[16];
    R_MatrixIdentity(identity);
    memset(flat, 0, sizeof flat);
    R_MatrixIdentity(mirror);
    mirror[0] = -1.0f;
    R_MatrixIdentity(far_off);
    far_off[0] = FLT_MAX;
    R_ModelState state = plain_state();
    state.lights = (R_LightState){.enabled = true,
                                  .ambient = {0.5f, 0.5f, 0.5f},
                                  .diffuse_color = {0.5f, 0.5f, 0.5f},
                                  .diffuse_direction = {0.0f, 0.0f, 1.0f}};
    Test_Check(R_ViewSet(0, identity, identity) == MOTECH_OK, "a view");
    const uint32_t flags[] = {0u, PACK_PART_CPU_LIT, PACK_PART_UNSHADED};
    for (size_t f = 0; f < 3; ++f)
        for (int shape = 0; shape < 4; ++shape) {
            Mesh m;
            mesh_init(&m, flags[f]);
            m.model.normals = m.normals;
            if (shape == 1) { /* every corner in one place */
                for (int i = 0; i < 4; ++i)
                    memset(m.vertices[i].position, 0, sizeof m.vertices[i].position);
            } else if (shape == 2) { /* faces whose area overflows a float */
                for (int i = 0; i < 4; ++i)
                    for (int k = 0; k < 2; ++k)
                        m.vertices[i].position[k] *= 1.0e36f;
                m.model.normals = NULL;
            } else if (shape == 3) { /* authored normals that are zero, huge or no number at all */
                memset(m.normals[0], 0, sizeof m.normals[0]);
                m.normals[1][0] = FLT_MAX;
                m.normals[2][1] = INFINITY;
                m.normals[3][2] = NAN;
            }
            const R_ModelHandle model = R_ModelRegister(&m.model);
            Test_Check(model != R_MODEL_INVALID, "a degenerate model registers");
            draw_lit(model, identity, &state);
            draw_lit(model, mirror, &state);
            draw_lit(model, flat, &state);
            R_ModelRelease(model);
        }

    Mesh m;
    mesh_init(&m, 0);
    const R_ModelHandle model = R_ModelRegister(&m.model);
    Test_Check(model != R_MODEL_INVALID, "a model");
    R_LightsReset();
    Test_Check(R_FrameBegin(TARGET, TARGET) == MOTECH_OK, "a frame opens");
    Test_Check(R_ModelDrawStatic(model, far_off, &state) == MOTECH_ERR_INVALID,
               "vertices placed past the range of a float are refused");
    far_off[0] = NAN;
    Test_Check(R_ModelDrawStatic(model, far_off, &state) == MOTECH_ERR_INVALID &&
                   R_ModelDrawStatic(model, NULL, &state) == MOTECH_ERR_INVALID,
               "a hostile world matrix is refused");
    R_ModelState bad = state;
    bad.variation = -2;
    Test_Check(R_ModelDrawStatic(model, identity, &bad) == MOTECH_ERR_INVALID,
               "an unknown variation");
    bad = state;
    bad.mix = R_MIX_COUNT;
    Test_Check(R_ModelDrawStatic(model, identity, &bad) == MOTECH_ERR_INVALID, "an unknown mix");
    bad = state;
    bad.fill = R_FILL_FADE;
    Test_Check(R_ModelDrawStatic(model, identity, &bad) == MOTECH_ERR_INVALID,
               "a fill its mix does not take");
    bad = state;
    bad.owner = UINT64_MAX;
    R_InterpGlobalReset();
    Test_Check(R_ModelDrawStatic(model, identity, &bad) == MOTECH_ERR_NOT_FOUND,
               "an owner with no pose");

    R_Vertex *strip = calloc(100000, sizeof *strip);
    Test_Check(strip != NULL, "memory for a long ribbon");
    const R_MaterialSpec spec = R_MaterialDefault(R_TEXTURE_NONE);
    const R_MaterialHandle ribbon = R_RegisterMaterial(&spec);
    Test_Check(R_RibbonDraw(strip, 100000, ribbon, &state) == MOTECH_OK, "a long ribbon draws");
    Test_Check(R_SkyDraw(strip, 100000, R_TEXTURE_NONE, &state) == MOTECH_OK,
               "a long sky fan draws");
    const uint32_t counts[] = {0u, 1u, 2u, UINT32_MAX};
    for (size_t i = 0; i < 4; ++i)
        Test_Check(R_RibbonDraw(strip, counts[i], ribbon, &state) == MOTECH_ERR_INVALID &&
                       R_SkyDraw(strip, counts[i], R_TEXTURE_NONE, &state) == MOTECH_ERR_INVALID,
                   "a strip too short or past its index range is refused unread");
    Test_Check(R_RibbonDraw(strip, 3, R_MATERIAL_NONE, &state) == MOTECH_ERR_NOT_FOUND,
               "an unknown material");
    R_FramePacket packet = {0};
    Test_Check(R_FrameEnd(&packet) == MOTECH_OK, "the frame ends");
    R_FramePacketFree(&packet);
    free(strip);

    Test_Check(R_ModelAlphaSet(-0.0f) == MOTECH_OK &&
                   R_ModelAlphaSet(nextafterf(1.0f, 2.0f)) == MOTECH_ERR_INVALID &&
                   R_ModelAlphaSet(nextafterf(0.0f, -1.0f)) == MOTECH_ERR_INVALID &&
                   R_ModelAlphaSet(1.0f) == MOTECH_OK,
               "alpha is exactly 0 to 1");
    R_ModelRelease(UINT32_MAX);
    R_ModelRelease(model);
}

int main(void) {
    interp_rates();
    interp_records();
    interp_degenerate();
    light_refusals();
    light_merging();
    light_budget();
    light_camera_and_casters();
    light_lifetimes();
    stress_bind();
    model_refusals();
    model_edges();
    R_ModelShutdown();
    R_PluginShutdown();
    R_RegistryClear();
    puts("renderer world stress ok");
    return 0;
}
