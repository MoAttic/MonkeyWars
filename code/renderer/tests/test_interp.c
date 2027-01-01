/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Automated unit tests for engine-level transform interpolation (code/renderer/r_interp.h):
 * - 1P, 2P, 3P, 4P, and 32P viewport camera scaling (no hardcoded 1P or 4P limits)
 * - Players, actors/bones, held view weapons, pickups, projectiles, particles, ribbons
 * - Smooth alpha progression in [0, 1] with exact endpoints at 0 and 1
 * - Quaternion slerp rotation fidelity (no scale collapse on 90-degree spins)
 * - Explicit camera cuts, player respawns, model/weapon tag switches, skipped ticks, and teleport jump snapping
 * - Stale track reclamation across long runs without unbounded growth */
#include "renderer/r_interp.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks;
static int failures;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++checks;                                                                \
        if (!(cond)) {                                                           \
            ++failures;                                                          \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        }                                                                        \
    } while (0)

typedef struct {
    float x, y, z; /* translation */
    float deg;     /* yaw */
    float scale;
} Pose;

static void make_translation_yaw(Pose pose, float out[16])
{
    const float rad = pose.deg * 0.01745329252f;
    const float c = cosf(rad) * pose.scale;
    const float s = sinf(rad) * pose.scale;
    memset(out, 0, 16u * sizeof(float));
    out[0] = c;
    out[2] = -s;
    out[5] = pose.scale;
    out[8] = s;
    out[10] = c;
    out[12] = pose.x;
    out[13] = pose.y;
    out[14] = pose.z;
    out[15] = 1.0f;
}

static bool same_matrix(const float a[16], const float b[16])
{
    for (int i = 0; i < 16; ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

static void encode_fixed_mtx(const float mf[16], int32_t words[16])
{
    for (int i = 0; i < 4; ++i) {
        for (int j = 0; j < 4; j += 2) {
            const int32_t a = (int32_t)lroundf(mf[i * 4 + j] * 65536.0f);
            const int32_t b = (int32_t)lroundf(mf[i * 4 + j + 1] * 65536.0f);
            words[i * 2 + j / 2] = (int32_t)(((uint32_t)a & 0xffff0000u) | (((uint32_t)b >> 16u) & 0x0000ffffu));
            words[8 + i * 2 + j / 2] = (int32_t)((((uint32_t)a & 0x0000ffffu) << 16u) | ((uint32_t)b & 0x0000ffffu));
        }
    }
}

static void test_multi_viewport_scaling_1p_to_32p(void)
{
    static const size_t counts[] = {1, 2, 3, 4, 8, 16, 32};
    for (size_t c = 0; c < sizeof(counts) / sizeof(counts[0]); ++c) {
        const size_t views = counts[c];
        R_InterpState *st = R_InterpCreate();
        CHECK(st != NULL);

        /* Tick 1: baseline for all active viewports and their held weapons. */
        R_InterpBeginTick(st);
        for (size_t v = 0; v < views; ++v) {
            float proj[16], wproj[16];
            make_translation_yaw((Pose){(float)v * 10.0f, 0.0f, 0.0f, (float)v * 5.0f, 1.0f}, proj);
            make_translation_yaw((Pose){(float)v * 10.0f, 1.0f, 0.0f, (float)v * 5.0f, 1.0f}, wproj);
            const uint64_t cam_owner = 0x10000u + v * 0x400u;
            const uintptr_t proj_addr = (uintptr_t)(0x80100000u + v * 0x80u);
            const uintptr_t wproj_addr = (uintptr_t)(0x80200000u + v * 0x80u);
            R_InterpRecord(st, cam_owner, R_INTERP_CAMERA_PROJ, 0, 1u, proj_addr, proj, R_INTERP_FLAG_NONE);
            R_InterpRecord(st, cam_owner, R_INTERP_CAMERA_WEAPON_PROJ, 0, 1u, wproj_addr, wproj, R_INTERP_FLAG_NONE);
        }
        CHECK(R_InterpActiveCameraCount(st) == views);
        for (size_t v = 0; v < views; ++v) {
            R_InterpSample s;
            const uintptr_t proj_addr = (uintptr_t)(0x80100000u + v * 0x80u);
            CHECK(R_InterpLookupAddr(st, proj_addr, &s));
            CHECK(s.snapped == 1 && s.moved == 0);
        }

        /* Tick 2: every viewport moves smoothly by a distinct delta. */
        R_InterpBeginTick(st);
        for (size_t v = 0; v < views; ++v) {
            float proj[16], wproj[16];
            make_translation_yaw((Pose){(float)v * 10.0f + 4.0f, 0.0f, 0.0f, (float)v * 5.0f + 6.0f, 1.0f}, proj);
            make_translation_yaw((Pose){(float)v * 10.0f + 4.0f, 1.0f, 0.0f, (float)v * 5.0f + 6.0f, 1.0f}, wproj);
            const uint64_t cam_owner = 0x10000u + v * 0x400u;
            /* Alternating double-buffer address just like g_lightingBufferIndex ^= 1. */
            const uintptr_t proj_addr = (uintptr_t)(0x80100040u + v * 0x80u);
            const uintptr_t wproj_addr = (uintptr_t)(0x80200040u + v * 0x80u);
            R_InterpRecord(st, cam_owner, R_INTERP_CAMERA_PROJ, 0, 1u, proj_addr, proj, R_INTERP_FLAG_NONE);
            R_InterpRecord(st, cam_owner, R_INTERP_CAMERA_WEAPON_PROJ, 0, 1u, wproj_addr, wproj, R_INTERP_FLAG_NONE);
        }
        CHECK(R_InterpActiveCameraCount(st) == views);
        for (size_t v = 0; v < views; ++v) {
            R_InterpSample s;
            const uintptr_t proj_addr = (uintptr_t)(0x80100040u + v * 0x80u);
            const uintptr_t wproj_addr = (uintptr_t)(0x80200040u + v * 0x80u);
            CHECK(R_InterpLookupAddr(st, proj_addr, &s));
            CHECK(s.snapped == 0 && s.moved == 1);
            float mid[16], start[16], end[16];
            R_InterpEvalMatrix(s.prev, s.curr, 0.0f, s.kind, start);
            R_InterpEvalMatrix(s.prev, s.curr, 0.5f, s.kind, mid);
            R_InterpEvalMatrix(s.prev, s.curr, 1.0f, s.kind, end);
            CHECK(same_matrix(start, s.prev));
            CHECK(same_matrix(end, s.curr));
            CHECK(fabsf(mid[12] - ((float)v * 10.0f + 2.0f)) < 1e-5f);

            CHECK(R_InterpLookupAddr(st, wproj_addr, &s));
            CHECK(s.snapped == 0 && s.moved == 1);
        }

        R_InterpDestroy(st);
    }
}

static void test_cuts_respawns_model_swap_and_teleports(void)
{
    R_InterpState *st = R_InterpCreate();
    CHECK(st != NULL);

    const uint64_t cam0 = 0x20001u, cam1 = 0x20002u;
    const uint64_t player = 0x30001u, weapon = 0x30002u, projectile = 0x40001u;
    float m0[16], m1[16], m2[16];

    /* Tick 1 */
    R_InterpBeginTick(st);
    make_translation_yaw((Pose){0.0f, 0.0f, 0.0f, 0.0f, 1.0f}, m0);
    R_InterpRecord(st, cam0, R_INTERP_CAMERA_PROJ, 0, 1u, 0x1000u, m0, R_INTERP_FLAG_NONE);
    R_InterpRecord(st, cam1, R_INTERP_CAMERA_PROJ, 0, 1u, 0x1040u, m0, R_INTERP_FLAG_NONE);
    for (uint32_t b = 0; b < 8; ++b) {
        R_InterpRecord(st, player, R_INTERP_ACTOR_BONE, b, 100u, 0x2000u + b * 64u, m0, R_INTERP_FLAG_NONE);
    }
    R_InterpRecord(st, weapon, R_INTERP_ACTOR_BONE, 0, 500u, 0x3000u, m0, R_INTERP_FLAG_NONE);
    R_InterpRecord(st, projectile, R_INTERP_PARTICLE, 0, 77u, 0x4000u, m0, R_INTERP_FLAG_NONE);

    /* Tick 2: normal motion for all entities */
    R_InterpBeginTick(st);
    make_translation_yaw((Pose){10.0f, 0.0f, 0.0f, 12.0f, 1.0f}, m1);
    R_InterpRecord(st, cam0, R_INTERP_CAMERA_PROJ, 0, 1u, 0x1080u, m1, R_INTERP_FLAG_NONE);
    R_InterpRecord(st, cam1, R_INTERP_CAMERA_PROJ, 0, 1u, 0x10c0u, m1, R_INTERP_FLAG_NONE);
    for (uint32_t b = 0; b < 8; ++b) {
        R_InterpRecord(st, player, R_INTERP_ACTOR_BONE, b, 100u, 0x2400u + b * 64u, m1, R_INTERP_FLAG_NONE);
    }
    R_InterpRecord(st, weapon, R_INTERP_ACTOR_BONE, 0, 500u, 0x3040u, m1, R_INTERP_FLAG_NONE);
    R_InterpRecord(st, projectile, R_INTERP_PARTICLE, 0, 77u, 0x4040u, m1, R_INTERP_FLAG_NONE);

    R_InterpSample s;
    CHECK(R_InterpLookupAddr(st, 0x1080u, &s) && !s.snapped && s.moved);
    CHECK(R_InterpLookupAddr(st, 0x10c0u, &s) && !s.snapped && s.moved);
    CHECK(R_InterpLookupAddr(st, 0x2400u + 7u * 64u, &s) && !s.snapped && s.moved);
    CHECK(R_InterpLookupAddr(st, 0x3040u, &s) && !s.snapped && s.moved);
    CHECK(R_InterpLookupAddr(st, 0x4040u, &s) && !s.snapped && s.moved);

    /* Tick 3:
     * - cam0 is cut (respawn) -> snaps, while cam1 stays smooth!
     * - player is cut (respawn) -> ALL 8 bones snap on this tick!
     * - weapon switches model tag (500 -> 501) -> snaps!
     * - projectile teleports 5000 units -> teleport jump guard snaps! */
    R_InterpBeginTick(st);
    R_InterpCutOwner(st, cam0);
    R_InterpCutOwner(st, player);
    make_translation_yaw((Pose){20.0f, 0.0f, 0.0f, 24.0f, 1.0f}, m2);
    float m_tele[16];
    make_translation_yaw((Pose){5020.0f, 0.0f, 0.0f, 0.0f, 1.0f}, m_tele);
    R_InterpRecord(st, cam0, R_INTERP_CAMERA_PROJ, 0, 1u, 0x1100u, m2, R_INTERP_FLAG_NONE);
    R_InterpRecord(st, cam1, R_INTERP_CAMERA_PROJ, 0, 1u, 0x1140u, m2, R_INTERP_FLAG_NONE);
    for (uint32_t b = 0; b < 8; ++b) {
        R_InterpRecord(st, player, R_INTERP_ACTOR_BONE, b, 100u, 0x2800u + b * 64u, m2, R_INTERP_FLAG_NONE);
    }
    R_InterpRecord(st, weapon, R_INTERP_ACTOR_BONE, 0, 501u, 0x3080u, m2, R_INTERP_FLAG_NONE);
    R_InterpRecord(st, projectile, R_INTERP_PARTICLE, 0, 77u, 0x4080u, m_tele, R_INTERP_FLAG_NONE);

    CHECK(R_InterpLookupAddr(st, 0x1100u, &s) && s.snapped && !s.moved);
    CHECK(R_InterpLookupAddr(st, 0x1140u, &s) && !s.snapped && s.moved);
    for (uint32_t b = 0; b < 8; ++b) {
        CHECK(R_InterpLookupAddr(st, 0x2800u + b * 64u, &s) && s.snapped && !s.moved);
    }
    CHECK(R_InterpLookupAddr(st, 0x3080u, &s) && s.snapped && !s.moved);
    CHECK(R_InterpLookupAddr(st, 0x4080u, &s) && s.snapped && !s.moved);

    /* Tick 4: cut cleared automatically; cam0 and all player bones smoothly glide again. */
    R_InterpBeginTick(st);
    float m3[16];
    make_translation_yaw((Pose){30.0f, 0.0f, 0.0f, 36.0f, 1.0f}, m3);
    R_InterpRecord(st, cam0, R_INTERP_CAMERA_PROJ, 0, 1u, 0x1180u, m3, R_INTERP_FLAG_NONE);
    for (uint32_t b = 0; b < 8; ++b) {
        R_InterpRecord(st, player, R_INTERP_ACTOR_BONE, b, 100u, 0x2c00u + b * 64u, m3, R_INTERP_FLAG_NONE);
    }
    CHECK(R_InterpLookupAddr(st, 0x1180u, &s) && !s.snapped && s.moved);
    for (uint32_t b = 0; b < 8; ++b) {
        CHECK(R_InterpLookupAddr(st, 0x2c00u + b * 64u, &s) && !s.snapped && s.moved);
    }

    R_InterpDestroy(st);
}

static void test_quaternion_slerp_and_fixed_decode(void)
{
    /* 90-degree rigid spin on an actor bone must preserve unit basis length at alpha=0.5 (no linear shrinking). */
    float a[16], b[16], mid[16];
    make_translation_yaw((Pose){10.0f, 20.0f, 30.0f, 0.0f, 2.0f}, a);
    make_translation_yaw((Pose){30.0f, 40.0f, 50.0f, 90.0f, 2.0f}, b);
    R_InterpEvalMatrix(a, b, 0.5f, R_INTERP_ACTOR_BONE, mid);
    const float row0_len = sqrtf(mid[0] * mid[0] + mid[1] * mid[1] + mid[2] * mid[2]);
    const float row2_len = sqrtf(mid[8] * mid[8] + mid[9] * mid[9] + mid[10] * mid[10]);
    CHECK(fabsf(row0_len - 2.0f) < 1e-4f);
    CHECK(fabsf(row2_len - 2.0f) < 1e-4f);
    const float angle_deg = atan2f(mid[8], mid[0]) * (180.0f / 3.14159265f);
    CHECK(fabsf(angle_deg - 45.0f) < 1e-3f);
    CHECK(fabsf(mid[12] - 20.0f) < 1e-4f && fabsf(mid[13] - 30.0f) < 1e-4f && fabsf(mid[14] - 40.0f) < 1e-4f);

    /* Packed 16.16 fixed-point decode round-trip. */
    R_InterpState *st = R_InterpCreate();
    int32_t fixed_a[16], fixed_b[16];
    encode_fixed_mtx(a, fixed_a);
    encode_fixed_mtx(b, fixed_b);
    R_InterpBeginTick(st);
    R_InterpRecordPackedFixed(st, 0x999u, R_INTERP_RIBBON, 0, 1u, 0x5000u, fixed_a, R_INTERP_FLAG_NONE);
    R_InterpBeginTick(st);
    R_InterpRecordPackedFixed(st, 0x999u, R_INTERP_RIBBON, 0, 1u, 0x5040u, fixed_b, R_INTERP_FLAG_NONE);
    R_InterpSample s;
    CHECK(R_InterpLookupAddr(st, 0x5040u, &s) && !s.snapped && s.moved);
    CHECK(fabsf(s.prev[12] - 10.0f) < 1e-3f && fabsf(s.curr[12] - 30.0f) < 1e-3f);
    R_InterpDestroy(st);
}

/* The camera buffer a display list loads alternates every tick, and the graphics work can translate that list one tick
 * after the game built it. The sample of the list's own tick must still be there one tick on, with the values that
 * tick recorded, and gone after two. */
static void test_samples_of_the_tick_before_survive_one_tick(void)
{
    R_InterpState *st = R_InterpCreate();
    const uintptr_t buffers[2] = {0x80145448u, 0x80145488u};
    float m[16];
    R_InterpSample s;
    for (int tick = 0; tick < 8; ++tick) {
        make_translation_yaw((Pose){(float)tick * 4.0f, 0.0f, 0.0f, 0.0f, 1.0f}, m);
        R_InterpBeginTick(st);
        const uint64_t now = R_InterpTick(st);
        R_InterpRecord(st, 0xCA11u, R_INTERP_CAMERA_PROJ, 0, 1u, buffers[(unsigned)tick & 1u], m, R_INTERP_FLAG_NONE);
        CHECK(R_InterpLookupAddrAt(st, buffers[(unsigned)tick & 1u], now, &s));
        CHECK(!R_InterpLookupAddrAt(st, buffers[(unsigned)(tick + 1) & 1u], now, &s));
        if (tick >= 1) {
            /* This tick's own record: continuous, moved, prev the tick before. */
            CHECK(R_InterpLookupAddrAt(st, buffers[(unsigned)tick & 1u], now, &s) && !s.snapped && s.moved);
            CHECK(fabsf(s.curr[12] - (float)tick * 4.0f) < 1e-3f && fabsf(s.prev[12] - (float)(tick - 1) * 4.0f) < 1e-3f);
            /* The tick before: its buffer, with the values that tick recorded, though the track has moved on. */
            CHECK(R_InterpLookupAddrAt(st, buffers[(unsigned)(tick + 1) & 1u], now - 1u, &s));
            CHECK(fabsf(s.curr[12] - (float)(tick - 1) * 4.0f) < 1e-3f);
            if (tick >= 2) {
                CHECK(fabsf(s.prev[12] - (float)(tick - 2) * 4.0f) < 1e-3f && !s.snapped);
            }
            /* Not a buffer that tick recorded, and not a tick two back. */
            CHECK(!R_InterpLookupAddrAt(st, buffers[(unsigned)tick & 1u], now - 1u, &s));
            if (now >= 2u) {
                CHECK(!R_InterpLookupAddrAt(st, buffers[(unsigned)tick & 1u], now - 2u, &s));
            }
        }
    }
    R_InterpDestroy(st);
}

/* A picture that comes late has several ticks behind it, and only the last of them is shown. Every tick of such a burst
 * records its poses, so the tick before the shown one is whole: the picture glides from where that tick stood, and nothing
 * snaps. This runs bursts of 1 to 8 ticks in a row, the most the engine runs for one picture. */
static void test_catchup_leaves_the_tick_before_whole(void)
{
    enum { OWNERS = 9, BONES = 3, PICTURES = 24 };
    static const int bursts[] = {1, 2, 1, 3, 8, 1, 5, 2};
    static const uint32_t kinds[OWNERS] = {R_INTERP_CAMERA_PROJ, R_INTERP_CAMERA_WEAPON_PROJ, R_INTERP_CAMERA_HUD_PROJ,
                                           R_INTERP_ACTOR_BONE, R_INTERP_SIMPLE, R_INTERP_PARTICLE, R_INTERP_FX_QUAD,
                                           R_INTERP_RIBBON, R_INTERP_MARKER};
    R_InterpState *st = R_InterpCreate();
    CHECK(st != NULL);
    float m[16], shown[16];
    R_InterpSample now, before;
    int tick = 0;
    for (int picture = 0; picture < PICTURES; ++picture) {
        for (int left = bursts[(size_t)picture % (sizeof bursts / sizeof bursts[0])]; left > 0; --left) {
            ++tick;
            R_InterpBeginTick(st);
            for (uint32_t i = 0; i < OWNERS * BONES; ++i) {
                make_translation_yaw((Pose){(float)tick * 3.0f, (float)i, 0.0f, 0.0f, 1.0f}, m);
                R_InterpRecord(st, 0x900u + i / BONES, kinds[i / BONES], i % BONES, 1u, 0xB000u + i * 64u, m, R_INTERP_FLAG_NONE);
            }
        }
        if (tick < 2) {
            continue; /* the first tick has none before it */
        }
        const uint64_t newest = R_InterpTick(st);
        for (uint32_t i = 0; i < OWNERS * BONES; ++i) {
            const uintptr_t addr = 0xB000u + i * 64u;
            CHECK(R_InterpLookupOwner(st, 0x900u + i / BONES, kinds[i / BONES], i % BONES, &now));
            CHECK(!now.snapped && now.moved);
            CHECK(R_InterpLookupAddrAt(st, addr, newest - 1u, &before));
            /* The picture begins where the tick before ended, however many ticks no picture showed. */
            CHECK(same_matrix(now.prev, before.curr));
            CHECK(now.prev[12] == (float)(tick - 1) * 3.0f && now.curr[12] == (float)tick * 3.0f);
            R_InterpEvalMatrix(now.prev, now.curr, 0.0f, now.kind, shown);
            CHECK(fabsf(shown[12] - (float)(tick - 1) * 3.0f) < 1e-3f);
            R_InterpEvalMatrix(now.prev, now.curr, 0.5f, now.kind, shown);
            CHECK(fabsf(shown[12] - ((float)tick - 0.5f) * 3.0f) < 1e-3f);
        }
    }
    /* What the bursts guard against: a tick that records nothing leaves the next one no pose to glide from. */
    R_InterpBeginTick(st);
    CHECK(!R_InterpLookupAddrAt(st, 0xB000u, R_InterpTick(st), &before));
    R_InterpBeginTick(st);
    make_translation_yaw((Pose){(float)(tick + 2) * 3.0f, 0.0f, 0.0f, 0.0f, 1.0f}, m);
    R_InterpRecord(st, 0x900u, kinds[0], 0, 1u, 0xB000u, m, R_INTERP_FLAG_NONE);
    CHECK(R_InterpLookupOwner(st, 0x900u, kinds[0], 0, &now) && now.snapped);
    CHECK(!R_InterpLookupAddrAt(st, 0xB000u, R_InterpTick(st) - 1u, &before));
    R_InterpDestroy(st);
}

static void test_same_tick_double_update_and_reclamation(void)
{
    R_InterpState *st = R_InterpCreate();
    float m0[16], m1[16], m1b[16];
    make_translation_yaw((Pose){0.0f, 0.0f, 0.0f, 0.0f, 1.0f}, m0);
    make_translation_yaw((Pose){4.0f, 0.0f, 0.0f, 4.0f, 1.0f}, m1);
    make_translation_yaw((Pose){6.0f, 0.0f, 0.0f, 6.0f, 1.0f}, m1b);

    R_InterpBeginTick(st);
    R_InterpRecord(st, 0x777u, R_INTERP_CAMERA_PROJ, 0, 1u, 0x7000u, m0, R_INTERP_FLAG_NONE);

    /* Same tick updates camera twice: prev must remain m0 from tick 1, curr becomes m1b. */
    R_InterpBeginTick(st);
    R_InterpRecord(st, 0x777u, R_INTERP_CAMERA_PROJ, 0, 1u, 0x7040u, m1, R_INTERP_FLAG_NONE);
    R_InterpRecord(st, 0x777u, R_INTERP_CAMERA_PROJ, 0, 1u, 0x7040u, m1b, R_INTERP_FLAG_NONE);
    R_InterpSample s;
    CHECK(R_InterpLookupAddr(st, 0x7040u, &s) && !s.snapped && s.moved);
    CHECK(fabsf(s.prev[12] - 0.0f) < 1e-5f && fabsf(s.curr[12] - 6.0f) < 1e-5f);

    /* Churn thousands of transient particles across ticks without unbounded table growth. */
    for (uint64_t t = 0; t < 40; ++t) {
        R_InterpBeginTick(st);
        for (uint64_t p = 0; p < 120; ++p) {
            make_translation_yaw((Pose){(float)t, (float)p, 0.0f, 0.0f, 1.0f}, m1);
            R_InterpRecord(st, 0x100000u + t * 1000u + p, R_INTERP_PARTICLE, 0, 1u,
                           (uintptr_t)(0x80000u + p * 64u), m1, R_INTERP_FLAG_NONE);
        }
    }
    CHECK(R_InterpBindingCount(st) == 120u);
    R_InterpDestroy(st);
}

/* ---- camera versus first person weapon lock across interpolated subframes (GitHub issue 9) ---- */
static void mat_mul(const float a[16], const float b[16], float out[16])
{
    float t[16];
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            float v = 0.0f;
            for (int k = 0; k < 4; ++k)
                v += a[i * 4 + k] * b[k * 4 + j];
            t[i * 4 + j] = v;
        }
    memcpy(out, t, sizeof t);
}

/* The game's view projection: world to view (rigid, row vectors) times a perspective with the horizontal flip. */
static void make_view_projection(float px, float py, float pz, float yaw_deg, float out[16])
{
    const float rad = yaw_deg * 0.01745329252f, c = cosf(rad), s = sinf(rad);
    float v[16] = {c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, 0, 0, 0, 1}; /* the camera's rotation transposed */
    v[12] = -(px * v[0] + py * v[4] + pz * v[8]);
    v[13] = -(px * v[1] + py * v[5] + pz * v[9]);
    v[14] = -(px * v[2] + py * v[6] + pz * v[10]);
    float q[16] = {-1.2f, 0, 0, 0, 0, 1.6f, 0, 0, 0, 0, -1.02f, -1.0f, 0, 0, -32.0f, 0};
    mat_mul(v, q, out);
}

/* A weapon held at a fixed offset in front of the camera: its world pose follows the camera rigidly. */
static void make_held_pose(float px, float py, float pz, float yaw_deg, float out[16])
{
    const float rad = yaw_deg * 0.01745329252f, c = cosf(rad), s = sinf(rad);
    const float o[3] = {8.0f, -6.0f, 30.0f};
    memset(out, 0, 16u * sizeof(float));
    out[0] = c; out[2] = -s; out[5] = 1.0f; out[8] = s; out[10] = c; out[15] = 1.0f;
    out[12] = px + o[0] * c + o[2] * s;
    out[13] = py + o[1];
    out[14] = pz - o[0] * s + o[2] * c;
}

static void project_origin(const float vp[16], const float pose[16], float *x, float *y)
{
    float m[16];
    mat_mul(pose, vp, m); /* the pose's origin is its translation row */
    *x = m[12] / m[15];
    *y = m[13] / m[15];
}

static void test_camera_and_held_weapon_stay_locked_between_ticks(void)
{
    static const float yaws[] = {1.0f, 12.0f, 30.0f};
    for (size_t k = 0; k < sizeof yaws / sizeof yaws[0]; ++k) {
        float vp0[16], vp1[16], w0[16], w1[16], x0, y0, worst = 0.0f, naive = 0.0f;
        make_view_projection(3000.0f, 100.0f, -2000.0f, 0.0f, vp0);
        make_view_projection(3000.0f, 100.0f, -2000.0f, yaws[k], vp1);
        make_held_pose(3000.0f, 100.0f, -2000.0f, 0.0f, w0);
        make_held_pose(3000.0f, 100.0f, -2000.0f, yaws[k], w1);
        project_origin(vp0, w0, &x0, &y0);
        for (int a = 0; a <= 8; ++a) {
            const float alpha = (float)a / 8.0f;
            float vp[16], w[16], x, y;
            R_InterpEvalMatrix(vp0, vp1, alpha, R_INTERP_CAMERA_PROJ, vp);
            R_InterpEvalMatrix(w0, w1, alpha, R_INTERP_ACTOR_BONE, w);
            project_origin(vp, w, &x, &y);
            worst = fmaxf(worst, fmaxf(fabsf(x - x0), fabsf(y - y0)));
            /* The same camera blended entry by entry, as the registry did before. */
            for (int i = 0; i < 16; ++i)
                vp[i] = vp0[i] * (1.0f - alpha) + vp1[i] * alpha;
            project_origin(vp, w, &x, &y);
            naive = fmaxf(naive, fmaxf(fabsf(x - x0), fabsf(y - y0)));
        }
        /* The weapon is held still on screen at every subframe, however fast the camera turns in one tick. What
         * stays is the weapon's own offset blended as a position (its rotation arc against the chord). */
        CHECK(worst < 0.02f);
        if (yaws[k] >= 10.0f)
            CHECK(worst < 0.6f * naive);
        (void)fprintf(stderr, "weapon drift %.5f ndc (entry blend %.5f) across a %.0f degree tick\n", worst, naive,
                yaws[k]);
    }
}

/* A bone scaled along one axis keeps turning as a rotation at every subframe: its rows stay perpendicular. */
static void test_nonuniform_scale_keeps_rotating(void)
{
    float a[16], b[16], out[16];
    make_translation_yaw((Pose){0.0f, 0.0f, 0.0f, 0.0f, 1.0f}, a);
    make_translation_yaw((Pose){0.0f, 0.0f, 0.0f, 90.0f, 1.0f}, b);
    for (int i = 4; i < 8; ++i) {
        a[i] *= 2.0f;
        b[i] *= 2.0f;
    }
    for (int k = 1; k < 8; ++k) {
        R_InterpEvalMatrix(a, b, (float)k / 8.0f, R_INTERP_ACTOR_BONE, out);
        const float dot = out[0] * out[8] + out[1] * out[9] + out[2] * out[10];
        const float row0 = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
        const float row1 = sqrtf(out[4] * out[4] + out[5] * out[5] + out[6] * out[6]);
        CHECK(fabsf(dot) < 1e-4f && fabsf(row0 - 1.0f) < 1e-4f && fabsf(row1 - 2.0f) < 1e-4f);
    }
}

/* A menu model has two axes swapped, which mirrors it. It turns evenly and keeps its size at every subframe. */
static void test_mirrored_pose_keeps_rotating(void)
{
    float a[16], b[16], out[16];
    make_translation_yaw((Pose){0.0f, 0.0f, 0.0f, 0.0f, 0.5f}, a);
    make_translation_yaw((Pose){8.0f, 0.0f, 0.0f, 90.0f, 0.5f}, b);
    for (int i = 0; i < 3; ++i) {
        const float up_a = a[4 + i], up_b = b[4 + i];
        a[4 + i] = a[8 + i];
        a[8 + i] = up_a;
        b[4 + i] = b[8 + i];
        b[8 + i] = up_b;
    }
    for (int k = 0; k <= 8; ++k) {
        const float alpha = (float)k / 8.0f;
        R_InterpEvalMatrix(a, b, alpha, R_INTERP_ACTOR_BONE, out);
        const float row0 = sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2]);
        const float turned = acosf(fminf((out[0] * a[0] + out[1] * a[1] + out[2] * a[2]) / 0.25f, 1.0f));
        CHECK(fabsf(row0 - 0.5f) < 1e-4f && fabsf(turned - alpha * 1.5707963f) < 2e-3f && fabsf(out[12] - 8.0f * alpha) < 1e-4f);
        CHECK(fabsf(out[8] - a[8]) < 1e-4f && fabsf(out[9] - a[9]) < 1e-4f && fabsf(out[10] - a[10]) < 1e-4f);
    }
}

/* Evaluation depends on alpha alone. Frame rates from 60 to 100 thousand steps across one tick give the same matrices at
 * the same alpha, rise without a step back, and reach both ends exactly. */
static void test_evaluation_is_rate_independent(void)
{
    float prev[16], curr[16], out[16], again[16], half_rate_a[16], half_rate_b[16];
    make_translation_yaw((Pose){0.0f, 0.0f, 0.0f, 0.0f, 1.0f}, prev);
    make_translation_yaw((Pose){10.0f, 0.0f, 0.0f, 0.0f, 1.0f}, curr);
    const size_t rates[] = {60u, 10000u, 100000u};
    for (size_t r = 0; r < sizeof(rates) / sizeof(rates[0]); ++r) {
        float last = -1.0f;
        bool rises = true;
        for (size_t i = 0; i <= rates[r]; ++i) {
            const float alpha = (float)i / (float)rates[r];
            R_InterpEvalMatrix(prev, curr, alpha, R_INTERP_SIMPLE, out);
            rises = rises && out[12] >= last && fabsf(out[12] - 10.0f * alpha) < 1e-3f;
            last = out[12];
        }
        CHECK(rises);
        CHECK(last == 10.0f);
        R_InterpEvalMatrix(prev, curr, 0.0f, R_INTERP_SIMPLE, out);
        CHECK(out[12] == 0.0f);
    }
    R_InterpEvalMatrix(prev, curr, 0.5f, R_INTERP_SIMPLE, half_rate_a);
    R_InterpEvalMatrix(prev, curr, 50000.0f / 100000.0f, R_INTERP_SIMPLE, half_rate_b);
    R_InterpEvalMatrix(prev, curr, 0.5f, R_INTERP_SIMPLE, again);
    CHECK(same_matrix(half_rate_a, half_rate_b) && same_matrix(half_rate_a, again));
}

/* A NaN alpha draws the earlier pose, a matrix that is not finite is never published, and NULL is a no-op. */
static void test_non_finite_input_is_refused(void)
{
    float prev[16], curr[16], out[16];
    make_translation_yaw((Pose){1.0f, 2.0f, 3.0f, 0.0f, 1.0f}, prev);
    make_translation_yaw((Pose){9.0f, 2.0f, 3.0f, 0.0f, 1.0f}, curr);
    R_InterpEvalMatrix(prev, curr, NAN, R_INTERP_SIMPLE, out);
    CHECK(same_matrix(out, prev));
    R_InterpEvalMatrix(prev, curr, INFINITY, R_INTERP_SIMPLE, out);
    CHECK(same_matrix(out, curr));
    R_InterpEvalMatrix(NULL, curr, 0.5f, R_INTERP_SIMPLE, out);
    R_InterpEvalMatrix(prev, curr, 0.5f, R_INTERP_SIMPLE, NULL);
    CHECK(!R_InterpApplyViewTurn(NULL, 0.0f, 0.0f, out) && !R_InterpApplyViewTurn(prev, 0.0f, 0.0f, NULL));

    R_InterpState *st = R_InterpCreate();
    CHECK(st != NULL);
    R_InterpBeginTick(st);
    float bad[16];
    memcpy(bad, prev, sizeof bad);
    bad[7] = NAN;
    R_InterpRecord(st, 0x55u, R_INTERP_SIMPLE, 0, 1u, 0x9000u, bad, R_INTERP_FLAG_NONE);
    bad[7] = -INFINITY;
    R_InterpRecord(st, 0x55u, R_INTERP_SIMPLE, 0, 1u, 0x9000u, bad, R_INTERP_FLAG_NONE);
    R_InterpRecord(st, 0x55u, R_INTERP_KIND_COUNT, 0, 1u, 0x9000u, prev, R_INTERP_FLAG_NONE);
    R_InterpSample s;
    CHECK(!R_InterpLookupAddr(st, 0x9000u, &s) && !R_InterpLookupOwner(st, 0x55u, R_INTERP_SIMPLE, 0, &s));
    R_InterpDestroy(st);
}

/* Simulation at 37 Hz and pictures at 984 Hz: each picture blends at its own alpha, the position never steps back, and
 * each tick starts exactly where the one before it ended. */
static void test_odd_simulation_and_picture_rates(void)
{
    enum { TICK_HZ = 37, PICTURE_HZ = 984 };
    R_InterpState *st = R_InterpCreate();
    CHECK(st != NULL);
    float m[16], out[16] = {0};
    R_InterpSample s = {0};
    int tick = -1;
    float last = 0.0f;
    bool rises = true;
    for (int picture = 0; picture < PICTURE_HZ; ++picture) {
        const int due = picture * TICK_HZ / PICTURE_HZ;
        while (tick < due) {
            ++tick;
            R_InterpBeginTick(st);
            make_translation_yaw((Pose){(float)tick, 0.0f, 0.0f, 0.0f, 1.0f}, m);
            R_InterpRecord(st, 0x66u, R_INTERP_SIMPLE, 0, 1u, 0xA000u, m, R_INTERP_FLAG_NONE);
        }
        const float alpha = (float)(picture * TICK_HZ % PICTURE_HZ) / (float)PICTURE_HZ;
        CHECK(R_InterpLookupOwner(st, 0x66u, R_INTERP_SIMPLE, 0, &s));
        R_InterpEvalMatrix(s.prev, s.curr, alpha, s.kind, out);
        if (tick > 0) {
            rises = rises && out[12] >= last;
            last = out[12];
        }
    }
    CHECK(rises && tick == TICK_HZ - 1 && last > (float)(TICK_HZ - 3));
    R_InterpDestroy(st);
}

/* What only the draw records, such as a camera, misses the ticks that no picture shows. It glides on over them, one step
 * before the shown tick, as what every tick records does. A cut, a jump or a missed tick that a picture showed snaps. */
static void test_unseen_ticks_keep_a_drawn_track(void)
{
    static const int bursts[] = {1, 3, 8, 2, 12, 1};
    R_InterpState *st = R_InterpCreate();
    CHECK(st != NULL);
    float m[16];
    R_InterpSample s;
    int tick = 0;
    for (size_t picture = 0; picture < sizeof bursts / sizeof bursts[0]; ++picture) {
        for (int left = bursts[picture]; left > 0; --left) {
            ++tick;
            R_InterpBeginTick(st);
            if (left > 1) {
                R_InterpTickUnseen(st);
            }
        }
        make_translation_yaw((Pose){(float)tick * 6.0f, 0.0f, 0.0f, 0.0f, 1.0f}, m);
        R_InterpRecord(st, 0xD1u, R_INTERP_SIMPLE, 0, 1u, 0xD000u, m, R_INTERP_FLAG_NONE);
        CHECK(R_InterpLookupAddr(st, 0xD000u, &s));
        if (picture > 0) {
            CHECK(!s.snapped && s.moved);
            CHECK(fabsf(s.prev[12] - (float)(tick - 1) * 6.0f) < 1e-3f && s.curr[12] == (float)tick * 6.0f);
        }
    }

    /* A cut on an unseen tick still holds on the shown one. */
    R_InterpBeginTick(st);
    R_InterpTickUnseen(st);
    R_InterpCutOwner(st, 0xD1u);
    R_InterpBeginTick(st);
    R_InterpRecord(st, 0xD1u, R_INTERP_SIMPLE, 0, 1u, 0xD000u, m, R_INTERP_FLAG_NONE);
    CHECK(R_InterpLookupAddr(st, 0xD000u, &s) && s.snapped);

    /* A jump over unseen ticks is one that each step of it is too long for. */
    R_InterpBeginTick(st);
    R_InterpTickUnseen(st);
    R_InterpBeginTick(st);
    make_translation_yaw((Pose){(float)tick * 6.0f + 9000.0f, 0.0f, 0.0f, 0.0f, 1.0f}, m);
    R_InterpRecord(st, 0xD1u, R_INTERP_SIMPLE, 0, 1u, 0xD000u, m, R_INTERP_FLAG_NONE);
    CHECK(R_InterpLookupAddr(st, 0xD000u, &s) && s.snapped);

    /* A shown tick without the thing is a gap, also with an unseen one behind it. */
    R_InterpBeginTick(st);
    R_InterpBeginTick(st);
    R_InterpTickUnseen(st);
    R_InterpBeginTick(st);
    R_InterpRecord(st, 0xD1u, R_INTERP_SIMPLE, 0, 1u, 0xD000u, m, R_INTERP_FLAG_NONE);
    CHECK(R_InterpLookupAddr(st, 0xD000u, &s) && s.snapped);
    R_InterpDestroy(st);
}

int main(void)
{
    test_non_finite_input_is_refused();
    test_odd_simulation_and_picture_rates();
    test_evaluation_is_rate_independent();
    test_multi_viewport_scaling_1p_to_32p();
    test_cuts_respawns_model_swap_and_teleports();
    test_quaternion_slerp_and_fixed_decode();
    test_samples_of_the_tick_before_survive_one_tick();
    test_catchup_leaves_the_tick_before_whole();
    test_unseen_ticks_keep_a_drawn_track();
    test_same_tick_double_update_and_reclamation();
    test_camera_and_held_weapon_stay_locked_between_ticks();
    test_nonuniform_scale_keeps_rotating();
    test_mirrored_pose_keeps_rotating();
    (void)printf("test_interp: %s (%d checks, %d failures)\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
