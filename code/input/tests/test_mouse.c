/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "input/in_mouse.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>

#include "test_check.h"
#include "test_matrix.h"

#define NEAR(a, b) (fabs((a) - (b)) < 1e-9)

static IN_MouseTune factory(void)
{
    return (IN_MouseTune){.vertical_ratio = 100};
}

static void vertical_ratio(void)
{
    IN_MouseTune tune = factory();
    const int ratios[] = {25, 50, 100, 150, 200};
    for (size_t i = 0; i < sizeof ratios / sizeof *ratios; ++i) {
        tune.vertical_ratio = ratios[i];
        const NativeMouseLook out = IN_MouseUnits(&tune, 10, false, 8.0, -8.0);
        Test_Check(NEAR(out.x, 8.0), "the ratio leaves horizontal alone");
        Test_Check(NEAR(out.y, -8.0 * ratios[i] / 100.0), "the ratio scales vertical in percent of horizontal");
    }
}

static void sensitivity_scale(void)
{
    Test_Check(NEAR(IN_MouseSensitivityScale(1), 0.1), "minimum sensitivity is 0.1");
    Test_Check(NEAR(IN_MouseSensitivityScale(4), 0.4), "3200 DPI fine step 0.4");
    Test_Check(NEAR(IN_MouseSensitivityScale(8), 0.8), "1600 DPI fine step 0.8");
    Test_Check(NEAR(IN_MouseSensitivityScale(15), 1.5), "800 DPI fine step 1.5");
    Test_Check(NEAR(IN_MouseSensitivityScale(80), 8.0), "factory default 80 equals 8.0");
    Test_Check(NEAR(IN_MouseSensitivityScale(320), 32.0), "maximum sensitivity 320 equals 32.0");
}

static void invert(void)
{
    const IN_MouseTune tune = factory();
    const NativeMouseLook plain = IN_MouseUnits(&tune, 25, false, 3.5, 2.25);
    const NativeMouseLook flipped = IN_MouseUnits(&tune, 25, true, 3.5, 2.25);
    Test_Check(flipped.x == plain.x && flipped.y == -plain.y, "invert flips vertical only");
}

/* Raw On is a crisp 1 to 1 linear delta at every rate of the matrix: what the mouse moved in a frame is what the look gets,
 * and the same motion adds up to the same total at any rate. The expected values are computed from the count, never looked
 * up. No joystick damping, no clamp, no tail. */
static int one_rate(const TestMatrixRate *rate, void *user)
{
    (void)user;
    const double speeds[] = {40.0, 900.0, 6000.0}; /* counts per second: slow, normal, flick */
    const IN_MouseTune tune = factory();
    const double dt = TestMatrix_FrameSeconds(rate);
    for (size_t s = 0; s < sizeof speeds / sizeof *speeds; ++s) {
        double in_total = 0, out_total = 0;
        int exact = 1;
        for (unsigned i = 0; i < rate->hz; ++i) {
            const double dx = speeds[s] * dt * (i % 2 ? 0.5 : 1.5), dy = -dx * 0.25;
            const NativeMouseLook out = IN_MouseUnits(&tune, 10, false, dx, dy);
            exact = exact && out.x == dx && out.y == dy;
            in_total += dx;
            out_total += out.x;
        }
        Test_Check(exact, rate->label);
        Test_Check(out_total == in_total, "the total is the sum of the deltas");
    }
    const NativeMouseLook rest = IN_MouseUnits(&tune, 10, false, 0, 0);
    Test_Check(rest.x == 0 && rest.y == 0, "no motion gives no turn, no tail");
    const NativeMouseLook one = IN_MouseUnits(&tune, 10, false, 3.0, 2.0);
    const NativeMouseLook two = IN_MouseUnits(&tune, 10, false, 6.0, 4.0);
    const NativeMouseLook back = IN_MouseUnits(&tune, 10, false, -3.0, -2.0);
    Test_Check(two.x == 2 * one.x && two.y == 2 * one.y, "twice the counts is twice the turn");
    Test_Check(back.x == -one.x && back.y == -one.y, "reversed counts reverse the turn");
    /* A second of 1200 counts is the same turn at this rate as at any other. */
    double total = 0;
    for (unsigned i = 0; i < rate->hz; ++i)
        total += IN_MouseUnits(&tune, 10, false, 1200.0 * dt, 0).x;
    Test_Check(NEAR(total, 1200.0), "a second of motion is the same turn at every rate");
    return 0;
}

static void raw_one_to_one(void)
{
    Test_Check(TestMatrix_EachRate(one_rate, NULL) == 0, "every rate of the matrix passed");
    bool has_37 = false, has_984 = false;
    for (size_t i = 0; i < TEST_MATRIX_RATE_COUNT; ++i) {
        has_37 = has_37 || test_matrix_rates[i].hz == 37;
        has_984 = has_984 || test_matrix_rates[i].hz == 984;
    }
    Test_Check(has_37 && has_984, "the sweep includes 37 Hz and 984 Hz");
}

/* A sample that is not a number, or that scales past the finite range, turns nothing on either axis. */
static void bad_samples(void)
{
    const IN_MouseTune tune = factory();
    const double bad[] = {NAN, INFINITY, -INFINITY, DBL_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        const NativeMouseLook across = IN_MouseUnits(&tune, 320, false, bad[i], 1.0);
        const NativeMouseLook down = IN_MouseUnits(&tune, 320, true, 1.0, bad[i]);
        Test_Check(across.x == 0.0 && across.y == 0.0, "a bad horizontal count is refused");
        Test_Check(down.x == 0.0 && down.y == 0.0, "a bad vertical count is refused");
    }
    const NativeMouseLook none = IN_MouseUnits(NULL, 10, false, 1.0, 1.0);
    Test_Check(none.x == 0.0 && none.y == 0.0, "no tune is refused");
    Test_Check(NEAR(IN_MouseSensitivityScale(INT_MIN), 0.1) && NEAR(IN_MouseSensitivityScale(INT_MAX), 32.0),
               "a sensitivity out of range is held to its ends");
}

/* Counts as large as the awkward surface sizes, crossed in one frame, stay exact. */
static void surface_sized_counts(void)
{
    const IN_MouseTune tune = factory();
    for (size_t i = 0; i < TEST_MATRIX_SIZE_COUNT; ++i) {
        const TestMatrixSize *size = &test_matrix_sizes[i];
        const NativeMouseLook out = IN_MouseUnits(&tune, 10, false, (double)size->width, -(double)size->height);
        Test_Check(out.x == (double)size->width && out.y == -(double)size->height, size->label);
    }
}

/* The factory settings pass every count through bit for bit, whatever the time between two reads. */
static void shape_off_is_the_count(void)
{
    IN_MouseFilter filter = {0};
    IN_MouseTune tune = {.vertical_ratio = 100, .accel_strength = 100};
    const double times[] = {0.0, 0.001, 1.0 / 240, 1.0 / 60, 0.1, 5.0, NAN, -1.0};
    for (size_t i = 0; i < sizeof times / sizeof *times; ++i) {
        const NativeMouseLook out = IN_MouseShape(&filter, &tune, 37.25, -91.5, times[i]);
        Test_Check(out.x == 37.25 && out.y == -91.5 && filter.x == 0.0 && filter.y == 0.0, "off is the count itself");
    }
}

/* The gain grows with the speed of the whole motion and stops at twice the strength. */
static void acceleration(void)
{
    Test_Check(IN_MouseAccelGain(30, 0.0) == 1.0 && IN_MouseAccelGain(0, 5000.0) == 1.0 && IN_MouseAccelGain(30, NAN) == 1.0,
               "rest and no strength are a gain of 1");
    Test_Check(NEAR(IN_MouseAccelGain(30, 1000.0), 1.09375) && NEAR(IN_MouseAccelGain(30, 2000.0), 1.30) &&
                   NEAR(IN_MouseAccelGain(30, 4000.0), 1.60) && NEAR(IN_MouseAccelGain(30, 1e9), 1.60),
               "the gain grows by the strength at 2000 counts a second and stops at twice that");
    double before = 1.0, slope = 0.0;
    for (int speed = 10; speed <= 6000; speed += 10) {
        const double gain = IN_MouseAccelGain(100, speed), step = gain - before;
        Test_Check(step >= 0.0 && fabs(step - slope) < 1e-4, "the gain never falls and its slope has no corner");
        before = gain;
        slope = step;
    }
    Test_Check(IN_MouseAccelGain(20, 200.0) < 1.005, "a careful aim is the count within half a percent");
    IN_MouseFilter filter = {0};
    const IN_MouseTune tune = {.vertical_ratio = 100, .acceleration = 1, .accel_strength = 30};
    const NativeMouseLook fast = IN_MouseShape(&filter, &tune, 24.0, 32.0, 0.020);
    Test_Check(NEAR(fast.x, 24.0 * 1.3) && NEAR(fast.y, 32.0 * 1.3), "both axes take the one gain of the motion");
    filter = (IN_MouseFilter){0};
    const NativeMouseLook slow = IN_MouseShape(&filter, &tune, 1.0, 0.0, 0.0001);
    Test_Check(NEAR(slow.x, IN_MouseAccelGain(30, 60.0)), "one count is as slow in a short picture as in a tick");
    const NativeMouseLook untimed = IN_MouseShape(&filter, &tune, 12.0, 16.0, 0.0);
    Test_Check(untimed.x == 12.0 && untimed.y == 16.0, "no time passed is no speed");
}

/* The smoothing delays the counts at every rate of the matrix and loses none, and a switch to raw gives back what it holds. */
static int smooth_rate(const TestMatrixRate *rate, void *user)
{
    (void)user;
    IN_MouseFilter filter = {0};
    const IN_MouseTune tune = {.vertical_ratio = 100, .smoothing = 100};
    const double dt = TestMatrix_FrameSeconds(rate);
    const NativeMouseLook first = IN_MouseShape(&filter, &tune, 10.0, -4.0, dt);
    Test_Check(NEAR(first.x, 10.0 * (1.0 - exp(-dt / 0.025))) && first.x > 0.0 && first.x < 10.0, "a count starts to show at once");
    double x = first.x, y = first.y;
    for (unsigned i = 0; i < 2 * rate->hz; ++i) {
        const NativeMouseLook rest = IN_MouseShape(&filter, &tune, 0.0, 0.0, dt);
        x += rest.x;
        y += rest.y;
    }
    Test_Check(fabs(x - 10.0) < 1e-6 && fabs(y + 4.0) < 1e-6, "every count comes out in the end");
    return 0;
}

static void smoothing(void)
{
    Test_Check(IN_MouseSmoothWindow(0) == 0.0 && NEAR(IN_MouseSmoothWindow(50), 0.0125) && NEAR(IN_MouseSmoothWindow(100), 0.025) &&
                   NEAR(IN_MouseSmoothWindow(INT_MAX), 0.025) && IN_MouseSmoothWindow(INT_MIN) == 0.0,
               "the window is a share of 25 ms");
    Test_Check(TestMatrix_EachRate(smooth_rate, NULL) == 0, "every rate of the matrix passed");
    IN_MouseFilter filter = {0};
    IN_MouseTune tune = {.vertical_ratio = 100, .smoothing = 80};
    const NativeMouseLook held = IN_MouseShape(&filter, &tune, 10.0, 6.0, 0.01);
    tune.smoothing = 0;
    const NativeMouseLook raw = IN_MouseShape(&filter, &tune, 1.0, 1.0, 0.01);
    Test_Check(NEAR(held.x + raw.x, 11.0) && NEAR(held.y + raw.y, 7.0) && filter.x == 0.0 && filter.y == 0.0,
               "a switch to raw loses no motion");
    tune.smoothing = 80;
    (void)IN_MouseShape(&filter, &tune, 10.0, 6.0, 0.01);
    const NativeMouseLook bad = IN_MouseShape(&filter, &tune, NAN, 1.0, 0.01);
    Test_Check(bad.x == 0.0 && bad.y == 0.0 && filter.x == 0.0 && filter.y == 0.0, "a bad count turns nothing and leaves nothing");
    const NativeMouseLook none = IN_MouseShape(NULL, &tune, 1.0, 1.0, 0.01);
    Test_Check(none.x == 0.0 && none.y == 0.0, "no filter is refused");
}

/* One take of a turn that slows down and stops, shown by every picture of a rate as the counts come in. The counts wait for
 * the take, so each picture shapes all of them from the same filter. No setting lets a picture turn back, and the take gives
 * what the last picture showed. */
static int window_rate(const TestMatrixRate *rate, void *user)
{
    const IN_MouseTune *tune = user;
    const double dt = TestMatrix_FrameSeconds(rate);
    IN_MouseFilter taken = {0};
    for (int take = 0; take < 20; ++take) {
        double counts = 0.0, before = 0.0, elapsed = 0.0;
        IN_MouseFilter next = taken;
        while (elapsed < 1.0 / 30.0) {
            elapsed += dt;
            counts += elapsed < 0.010 ? 3.0 : 0.0;
            next = taken;
            const NativeMouseLook out = IN_MouseShape(&next, tune, counts, 0.0, elapsed);
            taken.gain = next.gain;
            Test_Check(out.x >= before, rate->label);
            before = out.x;
        }
        taken = (IN_MouseFilter){.x = next.x, .y = next.y};
    }
    return 0;
}

static void a_picture_never_turns_back(void)
{
    static IN_MouseTune tunes[] = {{.vertical_ratio = 100},
                                   {.vertical_ratio = 100, .acceleration = 1, .accel_strength = 100},
                                   {.vertical_ratio = 100, .smoothing = 100},
                                   {.vertical_ratio = 100, .acceleration = 1, .accel_strength = 100, .smoothing = 60}};
    for (size_t i = 0; i < sizeof tunes / sizeof *tunes; ++i)
        Test_Check(TestMatrix_EachRate(window_rate, &tunes[i]) == 0, "every rate of the matrix passed");
}

int main(void)
{
    bad_samples();
    shape_off_is_the_count();
    acceleration();
    smoothing();
    a_picture_never_turns_back();
    surface_sized_counts();
    raw_one_to_one();
    sensitivity_scale();
    vertical_ratio();
    invert();
    puts("native_mouse ok");
    return 0;
}
