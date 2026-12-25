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
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                        \
    } while (0)

/* The camera matrices are deterministic, so two that should match are compared as bytes. */
static bool same_bytes(const void *a, const void *b, size_t size)
{
    return memcmp(a, b, size) == 0;
}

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
    CHECK(same_bytes(s.prev, s.curr, sizeof(s.prev)));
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
    R_InterpRecord(st, 0xCA11u, R_INTERP_CAMERA_PROJ, 0, 1u | (1ull << 32u), 0x1040u, m, R_INTERP_FLAG_NONE);
    CHECK(R_InterpLookupAddr(st, 0x1040u, &s) && s.snapped);
    R_InterpDestroy(st);
}

static void project(const float m[16], const float p[3], float *x, float *y)
{
    const float cx = p[0] * m[0] + p[1] * m[4] + p[2] * m[8] + m[12];
    const float cy = p[0] * m[1] + p[1] * m[5] + p[2] * m[9] + m[13];
    const float cw = p[0] * m[3] + p[1] * m[7] + p[2] * m[11] + m[15];
    *x = cx / cw;
    *y = cy / cw;
}

static void test_late_view_turn_follows_the_mouse(void)
{
    float m[16] = {0}, turned[16] = {0}, x0, y0, x1, y1;
    const float ahead[3] = {0.0f, 0.0f, -100.0f};
    make_camera(0.0f, 0.0f, 0.0f, 0.0f, 60.0f, m);
    project(m, ahead, &x0, &y0);
    CHECK(R_InterpApplyViewTurn(m, 0.0f, 0.0f, turned));
    project(turned, ahead, &x1, &y1);
    CHECK(fabsf(x1 - x0) < 1e-4f && fabsf(y1 - y0) < 1e-4f);
    /* Mouse right: the camera turns right, so the point ahead slides left. 0.1 rad is 0.1303 of the half width here. */
    CHECK(R_InterpApplyViewTurn(m, 0.1f, 0.0f, turned));
    project(turned, ahead, &x1, &y1);
    CHECK(x1 < -0.12f && x1 > -0.14f && fabsf(y1 - y0) < 1e-4f);
    /* Mouse left is the mirror image. */
    CHECK(R_InterpApplyViewTurn(m, -0.1f, 0.0f, turned));
    project(turned, ahead, &x1, &y1);
    CHECK(x1 > 0.12f && x1 < 0.14f);
    /* Mouse up: the camera looks up, so the point ahead sinks. */
    CHECK(R_InterpApplyViewTurn(m, 0.0f, 0.1f, turned));
    project(turned, ahead, &x1, &y1);
    CHECK(y1 < -0.15f && fabsf(x1 - x0) < 1e-4f);
    /* The eye stays: a point on it still lands where it did, and a turn of a turn is the sum of the angles. */
    float twice[16] = {0}, once[16] = {0};
    CHECK(R_InterpApplyViewTurn(m, 0.05f, 0.0f, once) && R_InterpApplyViewTurn(once, 0.05f, 0.0f, twice));
    CHECK(R_InterpApplyViewTurn(m, 0.1f, 0.0f, turned));
    project(twice, ahead, &x0, &y0);
    project(turned, ahead, &x1, &y1);
    CHECK(fabsf(x0 - x1) < 1e-3f && fabsf(y0 - y1) < 1e-3f);
    /* What is no camera, or a bad angle, comes back unchanged. */
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    CHECK(!R_InterpApplyViewTurn(identity, 0.1f, 0.0f, turned) && same_bytes(turned, identity, sizeof identity));
    CHECK(!R_InterpApplyViewTurn(m, NAN, 0.0f, turned) && same_bytes(turned, m, sizeof turned));
}

int main(void)
{
    test_late_view_turn_follows_the_mouse();
    test_smooth_pan_stays_continuous();
    test_shot_cut_by_eye_jump_snaps();
    test_shot_cut_by_rotation_jump_snaps();
    test_cinema_window_tag_change_snaps();
    printf("test_interp_camera: %s (%d checks, %d failures)\n", failures ? "FAIL" : "ok", checks, failures);
    return failures ? 1 : 0;
}
