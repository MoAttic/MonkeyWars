/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Boundary input of the presentation and interpolation contracts: a view with no area has no cover
 * and draws nothing, a view past the range of a scissor never reaches the device, and a camera
 * matrix that cannot be split into a finite pose never produces a matrix that is not finite. */
#include "renderer/r_interp.h"
#include "renderer/r_present.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            ++failures;                                                                            \
            (void)fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                  \
        }                                                                                          \
    } while (0)

static const uint32_t kSizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}};

static R_Viewport view_of(float x, float y, float width, float height) {
    return (R_Viewport){
        .x = x, .y = y, .width = width, .height = height, .max_depth = 1.0f, .enabled = true};
}

static void check_cover(void) {
    static const float empty[][4] = {
        {5.0f, 0.0f, 1e-30f, 4.0f}, {0.0f, 5.0f, 4.0f, 1e-30f},   {-5.0f, -5.0f, 1e-30f, 1e-30f},
        {1e9f, 0.0f, 1e-30f, 4.0f}, {0.0f, 0.0f, -4.0f, 4.0f},    {0.0f, 0.0f, 4.0f, -0.0f},
        {NAN, 0.0f, 4.0f, 4.0f},    {0.0f, INFINITY, 4.0f, 4.0f},
    };
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; ++i) {
        const R_Viewport view = view_of(empty[i][0], empty[i][1], empty[i][2], empty[i][3]);
        R_Scissor out = {.x = 7, .width = 9};
        CHECK(!R_ViewportCover(&view, &out));
        CHECK(out.x == 7 && out.width == 9);
    }
    /* A sliver that starts inside a pixel still touches that pixel. */
    const R_Viewport sliver = view_of(5.5f, 0.0f, 1e-30f, 1.0f);
    R_Scissor out;
    CHECK(R_ViewportCover(&sliver, &out) && out.x == 5 && out.width == 1u && out.height == 1u);
    for (size_t s = 0; s < sizeof kSizes / sizeof kSizes[0]; ++s) {
        const R_Viewport whole = view_of(0.0f, 0.0f, (float)kSizes[s][0], (float)kSizes[s][1]);
        CHECK(R_ViewportCover(&whole, &out) && out.width == kSizes[s][0] &&
              out.height == kSizes[s][1]);
    }
}

static void resolve(const R_Viewport *view, uint32_t width, uint32_t height, R_PassTarget *out) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.viewport = *view;
    R_ResolvePassTarget(&pass, 1, width, height, out);
}

static bool covers_target(const R_PassTarget *t, uint32_t width, uint32_t height) {
    return t->viewport_x == 0.0f && t->viewport_y == 0.0f && t->viewport_w == (float)width &&
           t->viewport_h == (float)height;
}

/* A device refuses a viewport of negative size and keeps the one of the pass before, and a float
 * past int32 has no integer form. Neither may reach it. */
static void check_resolve(void) {
    static const float empty[][2] = {
        {-640.0f, 480.0f}, {640.0f, -480.0f}, {0.0f, 480.0f}, {640.0f, 0.0f}};
    static const float past[][4] = {{3e9f, 0.0f, 4.0f, 4.0f},
                                    {0.0f, -3e9f, 4.0f, 4.0f},
                                    {0.0f, 0.0f, FLT_MAX, 4.0f},
                                    {0.0f, 0.0f, 4.0f, 3e9f}};
    for (size_t s = 0; s < sizeof kSizes / sizeof kSizes[0]; ++s) {
        const uint32_t w = kSizes[s][0], h = kSizes[s][1];
        R_PassTarget t;
        for (size_t i = 0; i < sizeof empty / sizeof empty[0]; ++i) {
            const R_Viewport view = view_of(0.0f, 0.0f, empty[i][0], empty[i][1]);
            resolve(&view, w, h, &t);
            CHECK(covers_target(&t, w, h));
            CHECK(t.scissor_w == 0u && t.scissor_h == 0u);
        }
        for (size_t i = 0; i < sizeof past / sizeof past[0]; ++i) {
            const R_Viewport view = view_of(past[i][0], past[i][1], past[i][2], past[i][3]);
            resolve(&view, w, h, &t);
            CHECK(covers_target(&t, w, h));
        }
        /* A view partly outside the target keeps its own numbers. */
        const R_Viewport part = view_of(-3.0f, -2.0f, (float)w + 8.0f, (float)h + 8.0f);
        resolve(&part, w, h, &t);
        CHECK(t.viewport_x == -3.0f && t.viewport_w == (float)w + 8.0f && t.scissor_w == w &&
              t.scissor_h == h);
    }
}

/* A camera at the origin with a wide lens: view projection times the horizontal flip, row vectors.
 */
static void make_camera(float yaw, float out[16]) {
    const float c = cosf(yaw), s = sinf(yaw);
    const float f = 0.57735027f, n = 16.0f, fa = 4096.0f;
    const float x = -f / 1.3333f, z = -(fa + n) / (fa - n), zt = -2.0f * fa * n / (fa - n);
    const float m[16] = {c * x, 0.0f, -s * z, s,  0.0f, f,    0.0f, 0.0f,
                         s * x, 0.0f, c * z,  -c, 0.0f, 0.0f, zt,   0.0f};
    memcpy(out, m, sizeof m);
}

static bool all_finite(const float m[16]) {
    for (int i = 0; i < 16; ++i)
        if (!isfinite(m[i]))
            return false;
    return true;
}

/* Bit for bit, so a NaN that was copied through still matches. */
static bool same_bits(const float a[16], const float b[16]) {
    uint32_t x[16], y[16];
    memcpy(x, a, sizeof x);
    memcpy(y, b, sizeof y);
    return memcmp(x, y, sizeof x) == 0;
}

static void check_refused_turn(const float in[16]) {
    float out[16], same[16];
    memset(out, 0, sizeof out);
    CHECK(!R_InterpApplyViewTurn(in, 0.1f, 0.1f, out));
    CHECK(same_bits(out, in));
    memcpy(same, in, sizeof same);
    CHECK(!R_InterpApplyViewTurn(same, 0.1f, 0.1f, same));
    CHECK(same_bits(same, in));
}

static void check_camera(void) {
    float base[16], m[16], next[16], out[16];
    make_camera(0.0f, base);
    CHECK(R_InterpApplyViewTurn(base, 0.1f, 0.0f, out) && all_finite(out));

    static const int slots[] = {2, 6, 10, 12, 13, 14, 15};
    const float bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        for (size_t v = 0; v < sizeof bad / sizeof bad[0]; ++v) {
            memcpy(m, base, sizeof m);
            m[slots[i]] = bad[v];
            check_refused_turn(m);
        }
    }

    /* A finite matrix whose camera position is past the float range. */
    memcpy(m, base, sizeof m);
    m[12] = FLT_MAX;
    check_refused_turn(m);
    R_InterpEvalMatrix(m, m, 0.5f, R_INTERP_CAMERA_PROJ, out);
    CHECK(all_finite(out));
    CHECK(same_bits(out, m));

    /* Every picture of one tick at slow, odd and fast refresh rates. */
    make_camera(0.2f, next);
    static const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        for (int i = 0; i <= rates[r]; ++i) {
            R_InterpEvalMatrix(base, next, (float)i / (float)rates[r], R_INTERP_CAMERA_PROJ, out);
            CHECK(all_finite(out));
        }
    }
}

int main(void) {
    check_cover();
    check_resolve();
    check_camera();
    if (failures)
        (void)fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
