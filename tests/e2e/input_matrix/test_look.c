/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Headless end to end sweep of the MoTech look capture decision and the mouse look over every rate and size of
 * the test matrix. The expected capture is a boolean formula of the six facts, and the expected view is the sum of the counts the
 * test fed in, so no expected value comes from a table.
 */
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "e2e_check.h"
#include "motech/look_mailbox.h"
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

/** The tune of a surface: one count over its width is a full turn, and the view goes from straight down to straight up. */
static MoTechLookTune tune_of(const TestMatrixSize *size)
{
    return (MoTechLookTune){.yaw_per_count = 2.0 * pi / size->width,
                            .pitch_per_count = pi / size->height,
                            .pitch_min = -pi / 2.0,
                            .pitch_max = pi / 2.0};
}

/**
 * Checks the refusals of the look: non finite counts, or a tune with a bad scale or no pitch range, leave it unchanged.
 */
static void check_refusals(void)
{
    MoTechLook look = {0};
    const MoTechLookTune tune = {.yaw_per_count = 0.01, .pitch_per_count = 0.01, .pitch_min = -1.0, .pitch_max = 1.0};
    E2E_CHECK(motech_look_mouse(&look, &tune, 3.0, 4.0) == MOTECH_OK, "a finite count must be taken");
    const MoTechLook before = look;
    const double bad[] = {NAN, INFINITY, -INFINITY};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        MoTechLookTune bad_tune = tune;
        bad_tune.yaw_per_count = bad[i];
        E2E_CHECK(motech_look_mouse(&look, &tune, bad[i], 1.0) == MOTECH_ERR_INVALID, "a bad x count %zu", i);
        E2E_CHECK(motech_look_mouse(&look, &tune, 1.0, bad[i]) == MOTECH_ERR_INVALID, "a bad y count %zu", i);
        E2E_CHECK(motech_look_mouse(&look, &bad_tune, 1.0, 1.0) == MOTECH_ERR_INVALID, "a bad tune %zu", i);
        E2E_CHECK(E2E_SameBytes(&look, &before, sizeof look), "a refused count changed the look %zu", i);
    }
    const MoTechLookTune no_range = {.yaw_per_count = 0.01, .pitch_per_count = 0.01};
    E2E_CHECK(motech_look_mouse(&look, &no_range, 1.0, 1.0) == MOTECH_ERR_INVALID, "a tune with no pitch range");
    E2E_CHECK(motech_look_mouse(nullptr, &tune, 1.0, 1.0) == MOTECH_ERR_INVALID, "a null look");
    E2E_CHECK(motech_look_mouse(&look, nullptr, 1.0, 1.0) == MOTECH_ERR_INVALID, "a null tune");
    MoTechLookAngles out = {7.0, 7.0};
    E2E_CHECK(motech_look_consume(nullptr, &look, &out) == MOTECH_ERR_INVALID && out.yaw == 7.0 && out.pitch == 7.0,
              "a null view must write nothing");
    E2E_CHECK(motech_look_consume(&look, &look, nullptr) == MOTECH_ERR_INVALID, "a null movement");
}

/**
 * Checks the end of the pitch: a count past it is dropped, so the first count back moves the view.
 */
static void check_pitch_end(const TestMatrixSize *size)
{
    const MoTechLookTune tune = tune_of(size);
    MoTechLook look = {0};
    E2E_CHECK(motech_look_mouse(&look, &tune, 0.0, 3.0 * size->height) == MOTECH_OK, "a push past the end");
    E2E_CHECK(look.pitch == tune.pitch_max, "the pitch stopped at %g at %s", look.pitch, size->label);
    E2E_CHECK(motech_look_mouse(&look, &tune, 0.0, -1.0) == MOTECH_OK, "a count back");
    E2E_CHECK(E2E_Near(look.pitch, tune.pitch_max - tune.pitch_per_count, 1e-12), "the first count back moved to %g",
              look.pitch);
}

/** The largest difference between the cells of two rotations. */
static double rotation_gap(const MoTechLookRotation *a, const MoTechLookRotation *b)
{
    double gap = 0.0;
    for (size_t i = 0; i < 9; ++i)
        gap = fmax(gap, fabs((double)a->m[i] - (double)b->m[i]));
    return gap;
}

/**
 * Runs a few game ticks, each with pictures at the display rate. The input side turns the look and publishes it, and every
 * picture reads the sum of the counts at once. Each tick consumes what its window turned and no more.
 * @param rate Display rate: the pictures per tick come from it.
 * @param size Surface size: the angle of one count comes from it.
 */
static void check_pictures(const TestMatrixRate *rate, const TestMatrixSize *size)
{
    const unsigned pictures = rate->hz / TICK_HZ ? rate->hz / TICK_HZ : 1;
    const MoTechLookTune tune = tune_of(size);
    MoTechLookTune inverted = tune;
    inverted.invert_pitch = true;
    MoTechLookMailbox *box = motech_look_mailbox_create();
    E2E_CHECK(box != nullptr, "a mailbox");
    MoTechLook live = {0};
    MoTechLook flipped = {0};
    MoTechLook last_tick = {0};
    double yaw = 0.0;
    double pitch = 0.0;
    double tick_yaw = 0.0;
    double tick_pitch = 0.0;
    for (unsigned w = 0; w < WINDOWS; ++w) {
        for (unsigned j = 0; j < pictures; ++j) {
            const int dx = (int)((w * 31 + j * 17 + size->width) % 23) - 11;
            const int dy = (int)((w * 13 + j * 7 + size->height) % 19) - 9;
            E2E_CHECK(motech_look_mouse(&live, &tune, dx, dy) == MOTECH_OK, "a count");
            E2E_CHECK(motech_look_mouse(&flipped, &inverted, dx, dy) == MOTECH_OK, "an inverted count");
            E2E_CHECK(motech_look_mailbox_publish(box, &live) == MOTECH_OK, "publish");
            yaw += dx * tune.yaw_per_count;
            pitch = fmax(tune.pitch_min, fmin(tune.pitch_max, pitch + dy * tune.pitch_per_count));
            MoTechLook shown;
            E2E_CHECK(motech_look_mailbox_read(box, &shown) == MOTECH_OK, "picture");
            E2E_CHECK(E2E_Near(shown.turned, yaw, 1e-9) && E2E_Near(shown.pitch, pitch, 1e-9),
                      "%s %s window %u picture %u shows %g %g, wanted %g %g", rate->label, size->label, w, j, shown.turned,
                      shown.pitch, yaw, pitch);
            E2E_CHECK(E2E_Near(flipped.turned, shown.turned, 1e-12) && E2E_Near(flipped.pitch, -shown.pitch, 1e-9),
                      "inverted pitch must flip the sign of the pitch only");
        }
        const MoTechLook from = last_tick;
        MoTechLook now;
        MoTechLookAngles moved;
        E2E_CHECK(motech_look_mailbox_read(box, &now) == MOTECH_OK, "tick");
        E2E_CHECK(motech_look_consume(&now, &last_tick, &moved) == MOTECH_OK, "consume");
        E2E_CHECK(E2E_Near(moved.yaw, yaw - tick_yaw, 1e-9) && E2E_Near(moved.pitch, pitch - tick_pitch, 1e-9),
                  "%s %s: tick %u took %g %g", rate->label, size->label, w, moved.yaw, moved.pitch);
        tick_yaw = yaw;
        tick_pitch = pitch;
        MoTechLookRotation there;
        MoTechLookRotation still;
        E2E_CHECK(motech_look_rotation(&from, &now, &there) == MOTECH_OK, "the rotation of a late picture");
        E2E_CHECK(motech_look_rotation(&now, &last_tick, &still) == MOTECH_OK, "the rotation after the tick");
        const MoTechLookRotation identity = {{1, 0, 0, 0, 1, 0, 0, 0, 1}};
        E2E_CHECK(rotation_gap(&still, &identity) < 1e-6, "after the tick a picture turns no more");
        const bool turned = fabs(moved.yaw) > 1e-3 && fabs(moved.yaw) < pi;
        E2E_CHECK(!turned || rotation_gap(&there, &identity) > 1e-8, "a turn turns the picture before the tick");
        E2E_CHECK(motech_look_consume(&now, &last_tick, &moved) == MOTECH_OK && moved.yaw == 0.0 && moved.pitch == 0.0,
                  "a second consume gives nothing");
    }
    motech_look_mailbox_destroy(box);
}

/**
 * Checks a reset: every reader has the new view at once, a tick sees no turn in it and the input side must take it first.
 */
static void check_reset(const TestMatrixSize *size)
{
    const MoTechLookTune tune = tune_of(size);
    MoTechLookMailbox *box = motech_look_mailbox_create();
    E2E_CHECK(box != nullptr, "a mailbox");
    MoTechLook live = {0};
    MoTechLook last_tick = {0};
    MoTechLook now;
    MoTechLookAngles moved = {7.0, 7.0};
    bool reset = false;
    E2E_CHECK(motech_look_mouse(&live, &tune, 5.0, 5.0) == MOTECH_OK, "a count");
    E2E_CHECK(motech_look_mailbox_publish(box, &live) == MOTECH_OK, "publish");
    E2E_CHECK(motech_look_mailbox_reset(box, &tune, (MoTechLookAngles){1.0, 0.5}) == MOTECH_OK, "reset");
    E2E_CHECK(motech_look_mailbox_read(box, &now) == MOTECH_OK && now.yaw == 1.0 && now.pitch == 0.5, "the new view");
    E2E_CHECK(motech_look_consume(&now, &last_tick, &moved) == MOTECH_OK && moved.yaw == 0.0 && moved.pitch == 0.0,
              "a reset is no turn");
    E2E_CHECK(motech_look_mailbox_publish(box, &live) == MOTECH_OK, "an old view the input side still had in hand");
    E2E_CHECK(motech_look_mailbox_read(box, &now) == MOTECH_OK && now.yaw == 1.0 && now.pitch == 0.5, "never shows again");
    E2E_CHECK(motech_look_mailbox_accept(box, &live, &reset) == MOTECH_OK && reset, "the input side takes the reset");
    E2E_CHECK(motech_look_mailbox_publish(box, &live) == MOTECH_OK, "publish after the reset");
    motech_look_mailbox_destroy(box);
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
    check_pitch_end(size);
    check_reset(size);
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
    return TestMatrix_EachPair(run_pair, nullptr);
}
