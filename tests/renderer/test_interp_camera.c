/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Camera shot cuts: a cinematic camera that jumps between shots must snap, never smear across the world. */
#include "renderer/r_interp.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int checks;
static int failures;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++checks;                                                                \
        if (!(cond)) {                                                           \
            ++failures;                                                          \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);      \
        }                                                                        \
    } while (0)

static void mul(const float a[16], const float b[16], float out[16])
{
    float t[16];
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k) {
                s += a[r * 4 + k] * b[k * 4 + c];
            }
            t[r * 4 + c] = s;
        }
    }
    memcpy(out, t, sizeof(t));
}

/* View times perspective times horizontal flip, the way the game builds a camera matrix (row vectors). */
static void make_camera(float eye_x, float eye_y, float eye_z, float yaw_deg, float fov_deg, float out[16])
{
    const float r = yaw_deg * 0.01745329252f;
    const float c = cosf(r), s = sinf(r);
    float v[16] = {c, 0, -s, 0, 0, 1, 0, 0, s, 0, c, 0, 0, 0, 0, 1};
    /* View translation is -eye * rotation. */
    v[12] = -(eye_x * v[0] + eye_y * v[4] + eye_z * v[8]);
    v[13] = -(eye_x * v[1] + eye_y * v[5] + eye_z * v[9]);
    v[14] = -(eye_x * v[2] + eye_y * v[6] + eye_z * v[10]);
    const float f = 1.0f / tanf(fov_deg * 0.5f * 0.01745329252f);
    const float n = 16.0f, fa = 4096.0f;
    float p[16] = {f / 1.3333f, 0, 0, 0, 0, f, 0, 0, 0, 0, -(fa + n) / (fa - n), -1.0f,
                   0, 0, -2.0f * fa * n / (fa - n), 0};
    float flip[16] = {-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    float vp[16];
    mul(v, p, vp);
    mul(vp, flip, out);
}

static void record(R_InterpState *st, const float m[16], uintptr_t addr)
{
    R_InterpBeginTick(st);
    R_InterpRecord(st, 0xCA11u, R_INTERP_CAMERA_PROJ, 0, 1u, addr, m, R_INTERP_FLAG_NONE);
}

static void test_smooth_pan_stays_continuous(void)
{
    R_InterpState *st = R_InterpCreate();
    R_InterpSample s;
    float m[16];
    for (int i = 0; i < 8; ++i) {
        make_camera(100.0f + 20.0f * (float)i, 50.0f, 0.0f, 3.0f * (float)i, 60.0f, m);
        record(st, m, 0x1000u + (uintptr_t)i * 0x40u);
    }
    CHECK(R_InterpLookupAddr(st, 0x1000u + 7u * 0x40u, &s) && !s.snapped && s.moved);
    R_InterpDestroy(st);
}

static void test_shot_cut_by_eye_jump_snaps(void)
{
    R_InterpState *st = R_InterpCreate();
    R_InterpSample s;
    float m[16];
    make_camera(0.0f, 50.0f, 0.0f, 0.0f, 60.0f, m);
    record(st, m, 0x1000u);
    make_camera(10.0f, 50.0f, 0.0f, 1.0f, 60.0f, m);
    record(st, m, 0x1040u);
    CHECK(R_InterpLookupAddr(st, 0x1040u, &s) && !s.snapped);
    /* The next shot sits far away with the same heading. */
    make_camera(9000.0f, 50.0f, 7000.0f, 1.0f, 60.0f, m);
    record(st, m, 0x1080u);
    CHECK(R_InterpLookupAddr(st, 0x1080u, &s) && s.snapped && !s.moved);
    CHECK(memcmp(s.prev, s.curr, sizeof(s.prev)) == 0);
    R_InterpDestroy(st);
}

static void test_shot_cut_by_rotation_jump_snaps(void)
{
    R_InterpState *st = R_InterpCreate();
    R_InterpSample s;
    float m[16];
    make_camera(0.0f, 50.0f, 0.0f, 0.0f, 60.0f, m);
    record(st, m, 0x1000u);
    make_camera(0.0f, 50.0f, 0.0f, 150.0f, 60.0f, m);
    record(st, m, 0x1040u);
    CHECK(R_InterpLookupAddr(st, 0x1040u, &s) && s.snapped && !s.moved);
    R_InterpDestroy(st);
}

static void test_cinema_window_tag_change_snaps(void)
{
    R_InterpState *st = R_InterpCreate();
    R_InterpSample s;
    float m[16];
    make_camera(0.0f, 50.0f, 0.0f, 0.0f, 60.0f, m);
    R_InterpBeginTick(st);
    R_InterpRecord(st, 0xCA11u, R_INTERP_CAMERA_PROJ, 0, 1u, 0x1000u, m, R_INTERP_FLAG_NONE);
    make_camera(5.0f, 50.0f, 0.0f, 1.0f, 75.0f, m);
    R_InterpBeginTick(st);
    R_InterpRecord(st, 0xCA11u, R_INTERP_CAMERA_PROJ, 0, 1u | (1ull << 32), 0x1040u, m, R_INTERP_FLAG_NONE);
    CHECK(R_InterpLookupAddr(st, 0x1040u, &s) && s.snapped);
    R_InterpDestroy(st);
}

int main(void)
{
    test_smooth_pan_stays_continuous();
    test_shot_cut_by_eye_jump_snaps();
    test_shot_cut_by_rotation_jump_snaps();
    test_cinema_window_tag_change_snaps();
    printf("test_interp_camera: %s (%d checks, %d failures)\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
