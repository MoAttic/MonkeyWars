/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Headless end to end sweep of the MoTech cursor over every rate and size of the test matrix: the integer scale of
 * every target height against every reference height, the draw choice, and the quad that keeps the hotspot on the pointer
 * while the pointer crosses the surface at the display rate. The expected scale is whole number arithmetic on the heights.
 */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "e2e_check.h"
#include "motech/cursor.h"
#include "test_matrix.h"

typedef struct Context {
    const TestMatrixSize *target;
} Context;

/**
 * Computes the scale from whole numbers: the nearest integer of target over reference with halves up, at least 1.
 * @param target Target height in pixels.
 * @param reference Reference height in pixels.
 * @return The scale.
 */
static unsigned long expected_scale(unsigned target, unsigned reference)
{
    const unsigned long nearest = (2UL * target + reference) / (2UL * reference);
    return nearest < 1 ? 1 : nearest;
}

/**
 * Checks the scale of one target height against every reference height of the matrix.
 * @param reference Matrix size used as the reference.
 * @param user The context that holds the target.
 * @return Zero.
 */
static int run_reference(const TestMatrixSize *reference, void *user)
{
    const Context *c = user;
    const int got = motech_cursor_scale((float)c->target->height, (float)reference->height);
    const unsigned long want = expected_scale(c->target->height, reference->height);
    E2E_CHECK(got > 0 && (unsigned long)got == want, "scale of %s against %s gave %d, wanted %lu", c->target->label,
              reference->label, got, want);
    /* A target that is a whole multiple plus one half rounds up. */
    if (reference->height % 2 == 0)
        for (unsigned n = 0; n < 4; ++n) {
            const unsigned half = n * reference->height + reference->height / 2;
            E2E_CHECK(motech_cursor_scale((float)half, (float)reference->height) == (int)(n + 1),
                      "%u over %u is %u and a half and rounds up", half, reference->height, n);
        }
    return 0;
}

/**
 * Checks the scale of one target size against every reference.
 * @param target Matrix size used as the target.
 * @param user Unused.
 * @return Zero.
 */
static int run_target(const TestMatrixSize *target, void *user)
{
    (void)user;
    Context c = {target};
    return TestMatrix_EachSize(run_reference, &c);
}

/**
 * Checks the scale refusals and the top of the range.
 */
static void check_scale_limits(void)
{
    const float bad[] = {0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        E2E_CHECK(motech_cursor_scale(bad[i], 1080.0f) == 0, "a bad target height %zu", i);
        E2E_CHECK(motech_cursor_scale(1080.0f, bad[i]) == 0, "a bad reference height %zu", i);
    }
    E2E_CHECK(motech_cursor_scale((float)MOTECH_CURSOR_MAX_SCALE, 1.0f) == MOTECH_CURSOR_MAX_SCALE,
              "the largest scale is allowed");
    E2E_CHECK(motech_cursor_scale((float)(MOTECH_CURSOR_MAX_SCALE + 2), 1.0f) == 0, "a scale above the largest gives 0");
    E2E_CHECK(motech_cursor_scale(1.0f, 100000.0f) == 1, "a tiny target holds scale 1");
}

/**
 * Checks the draw choice for every combination of the four flags.
 */
static void check_decide(void)
{
    for (unsigned bits = 0; bits < 16; ++bits) {
        const bool present = bits & 1U;
        const bool hovering = bits & 2U;
        const bool custom = bits & 4U;
        const bool captured = bits & 8U;
        const MoTechCursorKind want = (!present || !custom || captured) ? MOTECH_CURSOR_HIDDEN
                                      : hovering                          ? MOTECH_CURSOR_HOVER
                                                                          : MOTECH_CURSOR_NORMAL;
        E2E_CHECK(motech_cursor_decide(present, hovering, custom, captured) == want, "cursor flags %u", bits);
    }
}

/**
 * Moves the pointer across the target width in one second of frames and checks that the hotspot stays on it.
 * @param rate Matrix rate: one quad per frame.
 * @param size Matrix size used as the surface.
 * @param user Unused.
 * @return Zero.
 */
static int run_pair(const TestMatrixRate *rate, const TestMatrixSize *size, void *user)
{
    (void)user;
    const uint8_t pixel[4] = {0};
    MoTechCursorSet set = {0};
    set.normal = (MoTechImage){size->width % 61 + 3, size->height % 59 + 5, pixel};
    set.hover = (MoTechImage){size->width % 53 + 9, size->height % 47 + 7, pixel};
    set.hotspot_x = (float)(rate->hz % 7) / 6.0f;
    set.hotspot_y = (float)(rate->hz % 5) / 4.0f;
    set.loaded = true;
    const int scale = motech_cursor_scale((float)size->height, 1080.0f);
    E2E_CHECK(scale >= 1, "scale at %s", size->label);
    const MoTechCursorKind kinds[] = {MOTECH_CURSOR_NORMAL, MOTECH_CURSOR_HOVER};
    for (size_t k = 0; k < 2; ++k) {
        const MoTechImage *image = kinds[k] == MOTECH_CURSOR_NORMAL ? &set.normal : &set.hover;
        for (unsigned i = 0; i <= rate->hz; ++i) {
            const MoTechCursorPlace place = {(float)((double)size->width * i / rate->hz),
                                             (float)((double)size->height * i / rate->hz), scale};
            MoTechQuad quad;
            E2E_CHECK(motech_cursor_quad(&set, kinds[k], &place, &quad) == MOTECH_OK, "quad frame %u", i);
            const double w = (double)image->width * scale;
            const double h = (double)image->height * scale;
            const double tolerance = 4e-6 * (w + h + size->width + size->height) + 1e-3;
            E2E_CHECK(quad.image == image && E2E_Near(quad.dst.w, w, tolerance) && E2E_Near(quad.dst.h, h, tolerance),
                      "%s %s: the quad size is %g by %g, wanted %g by %g", rate->label, size->label, quad.dst.w,
                      quad.dst.h, w, h);
            E2E_CHECK(E2E_Near(quad.dst.x + set.hotspot_x * quad.dst.w, place.x, tolerance) &&
                          E2E_Near(quad.dst.y + set.hotspot_y * quad.dst.h, place.y, tolerance),
                      "%s %s frame %u: the hotspot left the pointer", rate->label, size->label, i);
            E2E_CHECK(quad.src.w == 0.0f && quad.src.h == 0.0f && quad.color.r == 255 && quad.color.g == 255 &&
                          quad.color.b == 255 && quad.color.a == 255,
                      "the quad is a white whole image draw");
        }
    }
    MoTechQuad quad = {};
    quad.dst.x = 9.0f;
    MoTechCursorPlace place = {1.0f, 1.0f, scale};
    const MoTechCursorSet empty = {0};
    E2E_CHECK(motech_cursor_quad(&empty, MOTECH_CURSOR_NORMAL, &place, &quad) == MOTECH_ERR_INVALID, "an empty set");
    E2E_CHECK(motech_cursor_quad(&set, MOTECH_CURSOR_HIDDEN, &place, &quad) == MOTECH_ERR_INVALID, "a hidden kind");
    place.scale = 0;
    E2E_CHECK(motech_cursor_quad(&set, MOTECH_CURSOR_NORMAL, &place, &quad) == MOTECH_ERR_INVALID, "scale zero");
    place.scale = scale;
    place.x = NAN;
    E2E_CHECK(motech_cursor_quad(&set, MOTECH_CURSOR_NORMAL, &place, &quad) == MOTECH_ERR_INVALID, "a NaN position");
    E2E_CHECK(quad.dst.x == 9.0f && quad.dst.w == 0.0f && quad.image == nullptr,
              "a refused quad changed the out value");
    return 0;
}

/**
 * Runs the sweep.
 * @return Zero when every check held.
 */
int main(void)
{
    check_scale_limits();
    check_decide();
    const int scales = TestMatrix_EachSize(run_target, nullptr);
    return scales ? scales : TestMatrix_EachPair(run_pair, nullptr);
}
