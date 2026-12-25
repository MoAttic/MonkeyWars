/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Headless end to end sweep of the MoTech look capture decision and the late latched mouse look over every rate and
 * size of the test matrix. The expected capture is a boolean formula of the six facts, and the expected picture is the sum of
 * the counts the test fed in, so no expected value comes from a table.
 */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "e2e_check.h"
#include "motech/look.h"
#include "test_matrix.h"

enum : unsigned { HAS_MOUSE = 1, FOCUSED = 2, MENU = 4, CONSOLE = 8, PAUSED = 16, TOUCH = 32, FACTS = 64, BLOCKERS = MENU | CONSOLE | PAUSED | TOUCH };
enum { TICK_HZ = 20, WINDOWS = 5 };
static const double pi = 3.14159265358979323846;

/**
 * Checks the capture decision for every combination of the six facts.
 * @param rate Matrix rate, named in a failure.
 * @param size Matrix size, named in a failure.
 */
static void check_capture(const TestMatrixRate *rate, const TestMatrixSize *size)
{
    for (unsigned bits = 0; bits < FACTS; ++bits) {
        const MoTechCaptureInput in = {.has_mouse = bits & HAS_MOUSE,
                                       .focused = bits & FOCUSED,
                                       .menu_open = bits & MENU,
                                       .console_open = bits & CONSOLE,
                                       .paused = bits & PAUSED,
                                       .touch_mode = bits & TOUCH};
        const bool capture = (bits & HAS_MOUSE) && (bits & FOCUSED) && !(bits & BLOCKERS);
        const bool cursor = (bits & HAS_MOUSE) && !capture;
        const MoTechCaptureDecision out = motech_look_capture_decide(&in);
        E2E_CHECK(out.capture_relative == capture && out.show_system_cursor == cursor,
                  "capture facts %u at %s %s gave capture %d cursor %d", bits, rate->label, size->label,
                  out.capture_relative, out.show_system_cursor);
        E2E_CHECK(!(out.capture_relative && out.show_system_cursor), "capture and cursor both on for facts %u", bits);
    }
}

/**
 * Checks that a null input captures nothing and shows no cursor.
 */
static void check_null_decision(void)
{
    const MoTechCaptureDecision out = motech_look_capture_decide(nullptr);
    E2E_CHECK(!out.capture_relative && !out.show_system_cursor, "a null input must capture nothing");
}

/**
 * Checks the refusals of the latch: non finite counts or tunes leave it unchanged.
 */
static void check_refusals(void)
{
    MoTechLook look = {0};
    const MoTechLookTune tune = {.yaw_per_count = 0.01, .pitch_per_count = 0.01};
    E2E_CHECK(motech_look_add(&look, &tune, 3.0, 4.0) == MOTECH_OK, "a finite count must be taken");
    const MoTechLook before = look;
    const double bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        const MoTechLookTune bad_tune = {.yaw_per_count = bad[i], .pitch_per_count = 0.01};
        E2E_CHECK(motech_look_add(&look, &tune, bad[i], 1.0) == MOTECH_ERR_INVALID, "a bad x count %zu", i);
        E2E_CHECK(motech_look_add(&look, &tune, 1.0, bad[i]) == MOTECH_ERR_INVALID, "a bad y count %zu", i);
        E2E_CHECK(motech_look_add(&look, &bad_tune, 1.0, 1.0) == MOTECH_ERR_INVALID, "a bad tune %zu", i);
        E2E_CHECK(E2E_SameBytes(&look, &before, sizeof look),"a refused add changed the latch %zu", i);
    }
    MoTechLookOffset out = {7.0, 7.0};
    E2E_CHECK(motech_look_add(nullptr, &tune, 1.0, 1.0) == MOTECH_ERR_INVALID, "a null latch");
    E2E_CHECK(motech_look_add(&look, nullptr, 1.0, 1.0) == MOTECH_ERR_INVALID, "a null tune");
    E2E_CHECK(motech_look_picture(nullptr, 0.5, &out) == MOTECH_ERR_INVALID && out.yaw == 7.0 && out.pitch == 7.0,
              "a null latch picture must write nothing");
    E2E_CHECK(motech_look_picture(&look, 0.5, nullptr) == MOTECH_ERR_INVALID, "a null picture out");
}

/**
 * Checks that an alpha outside 0 to 1 or not finite counts as the nearest end.
 */
static void check_alpha_clamp(void)
{
    MoTechLook base = {0};
    const MoTechLookTune tune = {.yaw_per_count = 0.25, .pitch_per_count = 0.125};
    E2E_CHECK(motech_look_add(&base, &tune, 8.0, 8.0) == MOTECH_OK, "seed counts");
    motech_look_tick(&base);
    E2E_CHECK(motech_look_add(&base, &tune, 4.0, 4.0) == MOTECH_OK, "second window counts");
    const double alphas[] = {2.0, -1.0, INFINITY, NAN};
    const double ends[] = {1.0, 0.0, 1.0, 1.0};
    for (size_t i = 0; i < sizeof alphas / sizeof *alphas; ++i) {
        MoTechLook a = base;
        MoTechLook b = base;
        MoTechLookOffset got;
        MoTechLookOffset want;
        E2E_CHECK(motech_look_picture(&a, alphas[i], &got) == MOTECH_OK, "alpha %zu picture", i);
        E2E_CHECK(motech_look_picture(&b, ends[i], &want) == MOTECH_OK, "end %zu picture", i);
        E2E_CHECK(got.yaw == want.yaw && got.pitch == want.pitch, "alpha %zu must count as %g", i, ends[i]);
    }
}

/**
 * Checks take: it returns everything added since the last take, then nothing.
 * @param size Matrix size that sets the angle of one count.
 */
static void check_take(const TestMatrixSize *size)
{
    MoTechLook look = {0};
    const MoTechLookTune tune = {.yaw_per_count = 2.0 * pi / size->width, .pitch_per_count = pi / size->height};
    MoTechLookOffset out = {1.0, 1.0};
    E2E_CHECK(!motech_look_take(&look, &out) && out.yaw == 0.0 && out.pitch == 0.0, "an empty latch gives nothing");
    long sum_x = 0;
    long sum_y = 0;
    for (unsigned i = 0; i < size->width % 17 + 3; ++i) {
        const int dx = (int)((i * 5 + size->height) % 13) - 6;
        const int dy = (int)((i * 3 + size->width) % 11) - 5;
        E2E_CHECK(motech_look_add(&look, &tune, dx, dy) == MOTECH_OK, "add %u", i);
        sum_x += dx;
        sum_y += dy;
    }
    const bool moved = sum_x != 0 || sum_y != 0;
    E2E_CHECK(motech_look_take(&look, &out) == moved, "take must report movement %d", moved);
    E2E_CHECK(E2E_Near(out.yaw, (double)sum_x * tune.yaw_per_count, 1e-9) &&
                  E2E_Near(out.pitch, (double)sum_y * tune.pitch_per_count, 1e-9),
              "take gave %g %g at %s", out.yaw, out.pitch, size->label);
    E2E_CHECK(!motech_look_take(&look, &out) && out.yaw == 0.0 && out.pitch == 0.0, "a second take gives nothing");
}

/**
 * Runs a few game ticks, each with pictures at the display rate, and compares every picture with the sum of the counts.
 * The expected picture is the counts since the tick plus the carry that falls away, and the offset never jumps at a tick.
 * @param rate Display rate: the pictures per tick come from it.
 * @param size Surface size: the angle of one count comes from it.
 */
static void check_pictures(const TestMatrixRate *rate, const TestMatrixSize *size)
{
    const unsigned pictures = rate->hz / TICK_HZ ? rate->hz / TICK_HZ : 1;
    const MoTechLookTune tune = {.yaw_per_count = 2.0 * pi / size->width, .pitch_per_count = pi / size->height};
    MoTechLookTune inverted = tune;
    inverted.invert_pitch = true;
    MoTechLook look = {0};
    MoTechLook flipped = {0};
    double window_yaw = 0.0;
    double window_pitch = 0.0;
    double carry_yaw = 0.0;
    double carry_pitch = 0.0;
    for (unsigned w = 0; w < WINDOWS; ++w) {
        for (unsigned j = 0; j < pictures; ++j) {
            const int dx = (int)((w * 31 + j * 17 + size->width) % 23) - 11;
            const int dy = (int)((w * 13 + j * 7 + size->height) % 19) - 9;
            const double alpha = (double)(j + 1) / (double)pictures;
            E2E_CHECK(motech_look_add(&look, &tune, dx, dy) == MOTECH_OK, "add");
            E2E_CHECK(motech_look_add(&flipped, &inverted, dx, dy) == MOTECH_OK, "add inverted");
            window_yaw += dx * tune.yaw_per_count;
            window_pitch += dy * tune.pitch_per_count;
            MoTechLookOffset got;
            MoTechLookOffset flip;
            E2E_CHECK(motech_look_picture(&look, alpha, &got) == MOTECH_OK, "picture");
            E2E_CHECK(motech_look_picture(&flipped, alpha, &flip) == MOTECH_OK, "inverted picture");
            const double want_yaw = window_yaw + carry_yaw * (1.0 - alpha);
            const double want_pitch = window_pitch + carry_pitch * (1.0 - alpha);
            E2E_CHECK(E2E_Near(got.yaw, want_yaw, 1e-9) && E2E_Near(got.pitch, want_pitch, 1e-9),
                      "%s %s window %u picture %u gave %g %g, wanted %g %g", rate->label, size->label, w, j, got.yaw,
                      got.pitch, want_yaw, want_pitch);
            E2E_CHECK(E2E_Near(flip.yaw, got.yaw, 1e-12) && E2E_Near(flip.pitch, -got.pitch, 1e-9),
                      "inverted pitch must flip the sign of the pitch only");
        }
        /* The last picture sat at alpha 1, so it showed the whole window and the tick keeps it as the carry. */
        carry_yaw = window_yaw;
        carry_pitch = window_pitch;
        motech_look_tick(&look);
        motech_look_tick(&flipped);
        window_yaw = 0.0;
        window_pitch = 0.0;
        MoTechLookOffset again;
        E2E_CHECK(motech_look_picture(&look, 0.0, &again) == MOTECH_OK, "picture after tick");
        E2E_CHECK(E2E_Near(again.yaw, carry_yaw, 1e-9) && E2E_Near(again.pitch, carry_pitch, 1e-9),
                  "%s %s: the offset jumped at tick %u: %g %g against %g %g", rate->label, size->label, w, again.yaw,
                  again.pitch, carry_yaw, carry_pitch);
    }
}

/**
 * Runs every look check for one rate and size pair.
 * @param rate Matrix rate.
 * @param size Matrix size.
 * @param user Unused.
 * @return Zero.
 */
static int run_pair(const TestMatrixRate *rate, const TestMatrixSize *size, void *user)
{
    (void)user;
    check_capture(rate, size);
    check_take(size);
    check_pictures(rate, size);
    return 0;
}

/**
 * Runs the sweep.
 * @return Zero when every check held.
 */
int main(void)
{
    check_null_decision();
    check_refusals();
    check_alpha_clamp();
    return TestMatrix_EachPair(run_pair, nullptr);
}
