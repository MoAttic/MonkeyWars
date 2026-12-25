/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Transform and camera interpolation at fixed alphas, snaps and teleports, and the tick history
 * over many ticks at several tick rates, with owners that come and go so the tables rehash and
 * prune. */
#include "det.h"
#include "renderer/r_interp.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

static const float k_alphas[] = {0.0f, 0.25f, 0.5f, 0.75f, 1.0f};
enum { ALPHAS = 5 };

/* A rotation about the up axis with one scale per row and a translation, row major with row
 * vectors. */
static void pose(float m[16], float angle, float sx, float sy, float sz, float x, float y,
                 float z) {
    const float c = cosf(angle), s = sinf(angle);
    const float values[16] = {c * sx, 0.0f, -s * sx, 0.0f, 0.0f, sy, 0.0f, 0.0f,
                              s * sz, 0.0f, c * sz,  0.0f, x,    y,  z,    1.0f};
    memcpy(m, values, sizeof values);
}

/* A view projection of a camera at a world position turned about the up axis, as the game builds
 * it. */
static void camera(float m[16], float angle, float x, float y, float z) {
    const float c = cosf(angle), s = sinf(angle);
    const float qx = -1.2f, qy = 1.6f, qz = -1.002f, qw = -1.0f, qb = -20.0f;
    const float r[9] = {c, 0.0f, s, 0.0f, 1.0f, 0.0f, -s, 0.0f, c};
    const float t[3] = {-(x * r[0] + y * r[3] + z * r[6]), -(x * r[1] + y * r[4] + z * r[7]),
                        -(x * r[2] + y * r[5] + z * r[8])};
    for (int i = 0; i < 3; ++i) {
        m[i * 4 + 0] = r[i * 3 + 0] * qx;
        m[i * 4 + 1] = r[i * 3 + 1] * qy;
        m[i * 4 + 2] = r[i * 3 + 2] * qz;
        m[i * 4 + 3] = r[i * 3 + 2] * qw;
    }
    m[12] = t[0] * qx;
    m[13] = t[1] * qy;
    m[14] = t[2] * qz + qb;
    m[15] = t[2] * qw;
}

/* Bit equality of two matrices. */
static bool same_bits(const float a[16], const float b[16]) {
    return memcmp((const void *)a, (const void *)b, 16u * sizeof(float)) == 0;
}

static void digest_eval(Det_Digest *d, const float prev[16], const float curr[16], uint32_t kind) {
    float out[16];
    for (size_t a = 0; a < ALPHAS; ++a) {
        memset(out, Det_Poison(), sizeof out);
        R_InterpEvalMatrix(prev, curr, k_alphas[a], kind, out);
        for (int i = 0; i < 16; ++i)
            Test_Check(isfinite(out[i]), "an evaluated matrix is finite");
        if (a == 0)
            Test_Check(same_bits(out, prev), "alpha 0 is exactly the earlier pose");
        if (a == ALPHAS - 1)
            Test_Check(same_bits(out, curr), "alpha 1 is exactly the later pose");
        Det_Floats(d, out, 16);
    }
    R_InterpEvalMatrix(prev, curr, NAN, kind, out);
    Test_Check(same_bits(out, prev), "a NaN alpha draws the earlier pose");
    R_InterpEvalMatrix(prev, curr, -3.0f, kind, out);
    Test_Check(same_bits(out, prev), "alpha below 0 is held");
    R_InterpEvalMatrix(prev, curr, 7.0f, kind, out);
    Test_Check(same_bits(out, curr), "alpha above 1 is held");
}

void Det_InterpEvalScenario(Det_Digest *d, int variant) {
    const float nudge = (float)variant * 0.125f;
    float a[16], b[16], out[16];
    /* Turns that reach each branch of the matrix to quaternion conversion. */
    static const float turns[] = {0.3f, 2.9f, -2.9f, 3.14f};
    for (uint32_t kind = 0; kind < R_INTERP_KIND_COUNT; ++kind) {
        for (size_t t = 0; t < sizeof turns / sizeof *turns; ++t) {
            pose(a, turns[t] + nudge, 1.0f, 2.0f, 0.5f, 10.0f, -4.0f, 7.0f);
            pose(b, turns[t] + 0.7f, 1.5f, 2.0f, 0.75f, 30.0f + nudge, 4.0f, -9.0f);
            digest_eval(d, a, b, kind);
        }
        pose(a, 0.1f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
        pose(b, 0.2f, 1.0f, 1.0f, 1.0f, 8.0f, 0.0f, 0.0f);
        a[1] = 0.6f + nudge; /* sheared */
        digest_eval(d, a, b, kind);
        a[1] = 0.0f;
        a[5] = -1.0f - nudge; /* mirrored */
        digest_eval(d, a, b, kind);
    }
    pose(a, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
    pose(b, 0.0f, 1.0f, 1.0f, 1.0f, 8.0f + nudge, 4.0f, 2.0f);
    R_InterpEvalMatrix(a, b, 0.5f, R_INTERP_SIMPLE, out);
    Test_Check(out[12] == (8.0f + nudge) * 0.5f && out[13] == 2.0f && out[14] == 1.0f,
               "translation is linear");

    static const uint32_t cameras[] = {R_INTERP_CAMERA_PROJ, R_INTERP_CAMERA_WEAPON_PROJ,
                                       R_INTERP_CAMERA_HUD_PROJ};
    camera(a, 0.2f + nudge, 3000.0f, 120.0f, -4500.0f);
    camera(b, 0.9f + nudge, 3010.0f, 121.0f, -4480.0f);
    for (size_t c = 0; c < sizeof cameras / sizeof *cameras; ++c)
        digest_eval(d, a, b, cameras[c]);

    static const float turn[][2] = {{0.0f, 0.0f}, {0.25f, -0.1f}, {-1.5f, 1.2f}, {3.0f, 0.0f}};
    for (size_t i = 0; i < sizeof turn / sizeof *turn; ++i) {
        memset(out, Det_Poison(), sizeof out);
        Test_Check(R_InterpApplyViewTurn(a, turn[i][0], turn[i][1], out), "a camera turns");
        Det_Floats(d, out, 16);
    }
    Test_Check(!R_InterpApplyViewTurn(a, NAN, 0.0f, out) && same_bits(out, a),
               "a turn that is not finite copies the camera");
    pose(b, 0.4f, 1.0f, 1.0f, 1.0f, 1.0f, 2.0f, 3.0f);
    Test_Check(!R_InterpApplyViewTurn(b, 0.1f, 0.1f, out) && same_bits(out, b),
               "a world pose is no camera");
}

static void digest_sample(Det_Digest *d, bool found, const R_InterpSample *s) {
    Det_U64(d, found);
    if (!found)
        return;
    Det_Floats(d, s->prev, 16);
    Det_Floats(d, s->curr, 16);
    Det_U64(d, s->owner);
    Det_U64(d, s->kind);
    Det_U64(d, s->sub);
    Det_U64(d, s->snapped);
    Det_U64(d, s->moved);
}

static bool owner_sample(const R_InterpState *state, uint64_t owner, uint32_t kind,
                         R_InterpSample *out) {
    memset(out, Det_Poison(), sizeof *out);
    return R_InterpLookupOwner(state, owner, kind, 0, out);
}

/* Records one actor at x on a new tick and tells whether the step snapped. */
static bool step_actor(Det_Digest *d, R_InterpState *state, float x, uint64_t tag, uint32_t flags) {
    float m[16];
    pose(m, 0.0f, 1.0f, 1.0f, 1.0f, x, 0.0f, 0.0f);
    R_InterpBeginTick(state);
    R_InterpRecord(state, 7, R_INTERP_ACTOR_BONE, 0, tag, 0x1000, m, flags);
    R_InterpSample s;
    Test_Check(owner_sample(state, 7, R_INTERP_ACTOR_BONE, &s), "the actor is tracked");
    digest_sample(d, true, &s);
    Test_Check(!s.snapped || same_bits(s.prev, s.curr), "a snapped step holds one pose");
    return s.snapped != 0;
}

static void snap_checks(Det_Digest *d, R_InterpState *state, int variant) {
    const float base = (float)variant;
    Test_Check(step_actor(d, state, base, 1, 0), "a first record snaps");
    Test_Check(!step_actor(d, state, base + 10.0f, 1, 0), "a small step blends");
    Test_Check(step_actor(d, state, base + 5000.0f, 1, 0), "a teleport snaps");
    Test_Check(!step_actor(d, state, base + 5001.0f, 1, 0), "the next step blends again");
    Test_Check(step_actor(d, state, base + 5002.0f, 1, R_INTERP_FLAG_SNAP),
               "a flagged record snaps");
    Test_Check(step_actor(d, state, base + 5003.0f, 2, 0), "a new identity snaps");
    R_InterpCutOwner(state, 7);
    Test_Check(step_actor(d, state, base + 5004.0f, 2, 0), "a cut owner snaps");
    Test_Check(!step_actor(d, state, base + 5005.0f, 2, 0), "a cut is spent once");
    R_InterpBeginTick(state);
    Test_Check(step_actor(d, state, base + 5006.0f, 2, 0), "a skipped tick snaps");
    R_InterpReset(state);
    Test_Check(R_InterpBindingCount(state) == 0 &&
                   !owner_sample(state, 7, R_INTERP_ACTOR_BONE, &(R_InterpSample){0}),
               "a reset forgets every track");
    Det_U64(d, R_InterpTick(state));
    Test_Check(step_actor(d, state, base, 2, 0), "the first record after a reset snaps");

    float a[16], b[16];
    camera(a, 0.0f, base, 0.0f, 0.0f);
    camera(b, 2.0f, base, 0.0f, 0.0f);
    R_InterpBeginTick(state);
    R_InterpRecord(state, 9, R_INTERP_CAMERA_PROJ, 0, 1, 0x2000, a, 0);
    R_InterpBeginTick(state);
    R_InterpRecord(state, 9, R_INTERP_CAMERA_PROJ, 0, 1, 0x2000, b, 0);
    R_InterpSample s;
    Test_Check(owner_sample(state, 9, R_INTERP_CAMERA_PROJ, &s) && s.snapped &&
                   R_InterpActiveCameraCount(state) == 1,
               "a camera cut of more than a quarter turn snaps");
    digest_sample(d, true, &s);
    a[0] = NAN;
    R_InterpRecord(state, 11, R_INTERP_SIMPLE, 0, 1, 0x3000, a, 0);
    Test_Check(!owner_sample(state, 11, R_INTERP_SIMPLE, &s),
               "a matrix that is not finite is not published");

    /* 16.16 words: 8 integer halves, then 8 fraction halves. */
    int32_t words[16] = {0};
    words[0] = 0x00010000;
    words[2] = 0x00000001;
    words[5] = 0x00010000;
    words[7] = 0x00000001;
    words[6] = (int32_t)(((uint32_t)(100 + variant) << 16u) | 0xFFFDu);
    words[14] = (int32_t)0x80004000u;
    R_InterpRecordPackedFixed(state, 12, R_INTERP_SIMPLE, 0, 1, 0x4000, words, 0);
    Test_Check(owner_sample(state, 12, R_INTERP_SIMPLE, &s) && s.curr[0] == 1.0f &&
                   s.curr[5] == 1.0f && s.curr[12] == (float)(100 + variant) + 0.5f &&
                   s.curr[13] == -3.0f + 0.25f,
               "packed fixed words decode");
    digest_sample(d, true, &s);
}

/* One second of ticks. Some owners live on, two new ones appear every tick, so stale tracks pile up
 * and are pruned. */
static void history(Det_Digest *d, R_InterpState *state, int rate, int variant) {
    const uint64_t first = R_InterpTick(state);
    for (int tick = 0; tick < rate; ++tick) {
        R_InterpBeginTick(state);
        const uint64_t now = R_InterpTick(state);
        float m[16];
        for (uint64_t owner = 1; owner <= 4; ++owner) {
            const float x = (float)owner * 100.0f + (float)tick * (float)(1 + variant);
            pose(m, (float)tick * 0.01f, 1.0f, 1.0f, 1.0f, x, 0.0f, 0.0f);
            R_InterpRecord(state, owner, R_INTERP_SIMPLE, 0, 1,
                           (uintptr_t)(0x100 * owner + 0x10 * (now & 1u)), m, 0);
        }
        for (int n = 0; n < 2; ++n) {
            const uint64_t owner = 1000u + now * 2u + (uint64_t)n;
            pose(m, 0.0f, 1.0f, 1.0f, 1.0f, (float)(n + variant), 0.0f, 0.0f);
            R_InterpRecord(state, owner, R_INTERP_PARTICLE, 0, 1,
                           (uintptr_t)(0x100000u + owner * 64u), m, 0);
        }
        R_InterpSample s;
        for (uint64_t owner = 1; owner <= 4; ++owner) {
            memset(&s, Det_Poison(), sizeof s);
            const bool found =
                R_InterpLookupAddr(state, (uintptr_t)(0x100 * owner + 0x10 * (now & 1u)), &s);
            Test_Check(found && s.owner == owner && (tick == 0 || !s.snapped),
                       "a lasting owner blends every tick");
            digest_sample(d, found, &s);
        }
        if (tick > 0) {
            const uintptr_t before = (uintptr_t)(0x100 + 0x10 * ((now - 1u) & 1u));
            memset(&s, Det_Poison(), sizeof s);
            Test_Check(R_InterpLookupAddrAt(state, before, now - 1u, &s) && s.owner == 1,
                       "the last tick is kept");
            digest_sample(d, true, &s);
            Test_Check(!R_InterpLookupAddrAt(state, before, now - 2u, &s) &&
                           !R_InterpLookupAddrAt(state, before, now + 1u, &s),
                       "older and later ticks have nothing");
        }
        /* The picture's place between two ticks on a 240 Hz display. */
        const float alpha = (float)((tick * 240) % rate) / (float)rate;
        float out[16];
        Test_Check(R_InterpLookupOwner(state, 1, R_INTERP_SIMPLE, 0, &s), "the owner is found");
        R_InterpEvalMatrix(s.prev, s.curr, alpha, s.kind, out);
        Det_Floats(d, out, 16);
        Det_U64(d, R_InterpBindingCount(state));
    }
    Test_Check(R_InterpTick(state) == first + (uint64_t)rate, "one tick per step");
}

void Det_InterpHistoryScenario(Det_Digest *d, int variant) {
    static const int rates[] = {37, 60, 144, 984};
    R_InterpState *state = R_InterpCreate();
    Test_Check(state != NULL, "a registry");
    snap_checks(d, state, variant);
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r)
        history(d, state, rates[r], variant);

    /* A tick with more bindings than the first tables hold grows them. */
    R_InterpBeginTick(state);
    float m[16];
    for (uint64_t owner = 1; owner <= 2600; ++owner) {
        pose(m, 0.0f, 1.0f, 1.0f, 1.0f, (float)(owner + (uint64_t)variant), 0.0f, 0.0f);
        R_InterpRecord(state, owner, R_INTERP_MARKER, 0, 1, (uintptr_t)(owner * 64u), m, 0);
    }
    Test_Check(R_InterpBindingCount(state) == 2600, "every address is bound");
    for (uint64_t owner = 1; owner <= 2600; owner += 13) {
        R_InterpSample s;
        memset(&s, Det_Poison(), sizeof s);
        Test_Check(R_InterpLookupAddr(state, (uintptr_t)(owner * 64u), &s) && s.owner == owner,
                   "bindings survive growth");
        digest_sample(d, true, &s);
    }
    R_InterpDestroy(state);
}
