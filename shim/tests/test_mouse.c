/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/input/native_mouse.h"

#include <math.h>

#include "test_check.h"

#define NEAR(a, b) (fabs((a) - (b)) < 1e-9)

static NativeMouseTune factory(void)
{
    return (NativeMouseTune){.vertical_ratio = 100, .acceleration = 0, .accel_strength = 30, .smoothing = 0};
}

static void off_is_exactly_one(void)
{
    NativeMouseState state = {0};
    NativeMouseTune tune = factory();
    /* The defaults pass motion through bit for bit, at any frame time. */
    const double dts[] = {0.0, 0.001, 1.0 / 240, 1.0 / 60, 0.1};
    for (size_t i = 0; i < sizeof dts / sizeof *dts; ++i) {
        const NativeMouseLook out = native_mouse_process(&state, &tune, 37.0, -91.0, dts[i]);
        Test_Check(out.x == 37.0 && out.y == -91.0, "factory settings leave the motion unchanged");
    }
    /* Acceleration off ignores its strength, even at 100. */
    tune.accel_strength = 100;
    const NativeMouseLook fast = native_mouse_process(&state, &tune, 900.0, 900.0, 1.0 / 240);
    Test_Check(fast.x == 900.0 && fast.y == 900.0, "acceleration off is a gain of exactly 1");
}

static void accel_curve(void)
{
    Test_Check(native_mouse_accel_gain(30, 0) == 1.0, "gain 1 at rest");
    Test_Check(native_mouse_accel_gain(0, 5000) == 1.0, "strength 0 is gain 1");
    Test_Check(NEAR(native_mouse_accel_gain(30, 1000), 1.15), "half the knee speed adds half the strength");
    Test_Check(NEAR(native_mouse_accel_gain(30, 2000), 1.30), "the knee speed adds the strength");
    Test_Check(NEAR(native_mouse_accel_gain(30, 4000), 1.60), "twice the knee speed reaches the cap");
    Test_Check(NEAR(native_mouse_accel_gain(30, 400000), 1.60), "the gain stops at 1 + 2 * strength / 100");
    Test_Check(NEAR(native_mouse_accel_gain(100, 1e9), 3.0), "the largest gain is 3");

    NativeMouseState state = {0};
    NativeMouseTune tune = factory();
    tune.acceleration = 1;
    /* 20 counts in 10 ms is 2000 counts per second, gain 1.3. Gain follows the speed of the whole vector. */
    NativeMouseLook out = native_mouse_process(&state, &tune, 12.0, 16.0, 0.010);
    Test_Check(NEAR(out.x, 12.0 * 1.3) && NEAR(out.y, 16.0 * 1.3), "frame speed picks one gain for both axes");
    /* The same counts over a slow frame are slow motion, gain close to 1. */
    out = native_mouse_process(&state, &tune, 12.0, 16.0, 1.0);
    Test_Check(NEAR(out.x, 12.0 * (1.0 + 0.30 * 20.0 / 2000.0)), "slow motion keeps a small gain");
    out = native_mouse_process(&state, &tune, 12.0, 16.0, 0.0);
    Test_Check(out.x == 12.0 && out.y == 16.0, "no frame time means no acceleration");
    out = native_mouse_process(&state, &tune, 0, 0, 0.010);
    Test_Check(out.x == 0 && out.y == 0, "no motion stays still");
}

static void vertical_ratio(void)
{
    NativeMouseState state = {0};
    NativeMouseTune tune = factory();
    const int ratios[] = {25, 50, 100, 150, 200};
    for (size_t i = 0; i < sizeof ratios / sizeof *ratios; ++i) {
        tune.vertical_ratio = ratios[i];
        const NativeMouseLook out = native_mouse_process(&state, &tune, 8.0, -8.0, 1.0 / 60);
        Test_Check(NEAR(out.x, 8.0), "the ratio leaves horizontal alone");
        Test_Check(NEAR(out.y, -8.0 * ratios[i] / 100.0), "the ratio scales vertical in percent of horizontal");
    }
}

static void smoothing(void)
{
    Test_Check(native_mouse_smooth_window(0) == 0.0, "zero is off");
    Test_Check(NEAR(native_mouse_smooth_window(100), 0.050), "100 is 50 ms");
    Test_Check(NEAR(native_mouse_smooth_window(50), 0.025), "50 is 25 ms");

    NativeMouseState state = {0};
    NativeMouseTune tune = factory();
    tune.smoothing = 100;
    /* A step of motion reaches 1 - 1 / e of its size after one window, and the rest later. */
    const double window = 0.050;
    NativeMouseLook out = native_mouse_process(&state, &tune, 10.0, 0.0, window);
    Test_Check(NEAR(out.x, 10.0 * (1.0 - exp(-1.0))), "one window of time reaches 63 percent of a step");
    /* A burst then rest at a steady frame rate: the filter releases it all, so the total displacement is kept. */
    NativeMouseState burst = {0};
    double total = native_mouse_process(&burst, &tune, 10.0, -4.0, 1.0 / 240).x;
    double total_y = burst.y;
    for (int i = 0; i < 4000; ++i) {
        const NativeMouseLook rest = native_mouse_process(&burst, &tune, 0, 0, 1.0 / 240);
        total += rest.x;
        total_y += rest.y;
    }
    Test_Check(fabs(total - 10.0) < 1e-6 && fabs(total_y + 4.0) < 1e-6, "smoothing keeps the total displacement");
    Test_Check(fabs(burst.x) < 1e-9 && fabs(burst.y) < 1e-9, "the filter drains to rest");

    /* Zero smoothing adds no latency and drops the memory. */
    tune.smoothing = 0;
    out = native_mouse_process(&state, &tune, 5.0, 3.0, 1.0 / 60);
    Test_Check(out.x == 5.0 && out.y == 3.0 && state.x == 0 && state.y == 0, "smoothing 0 passes the frame at once");

    /* Smoothing a constant stream converges on it, and frame size does not change the end value. */
    tune.smoothing = 50;
    NativeMouseState fine = {0}, coarse = {0};
    NativeMouseLook a = {0}, b = {0};
    for (int i = 0; i < 480; ++i) a = native_mouse_process(&fine, &tune, 2.0, -2.0, 1.0 / 240);
    for (int i = 0; i < 120; ++i) b = native_mouse_process(&coarse, &tune, 8.0, -8.0, 1.0 / 60);
    Test_Check(NEAR(a.x, 2.0) && NEAR(a.y, -2.0), "a steady stream comes out at its own level");
    Test_Check(NEAR(b.x, 8.0) && NEAR(b.y, -8.0), "a steady stream at another frame rate comes out at its level");

    /* The window sets how fast the output follows: the larger window lags more after the same first frame. */
    NativeMouseState low = {0}, high = {0};
    NativeMouseTune low_tune = factory(), high_tune = factory();
    low_tune.smoothing = 20;
    high_tune.smoothing = 80;
    const double first_low = native_mouse_process(&low, &low_tune, 10.0, 0, 1.0 / 60).x;
    const double first_high = native_mouse_process(&high, &high_tune, 10.0, 0, 1.0 / 60).x;
    Test_Check(first_low > first_high && first_high > 0, "a larger window follows a new motion more slowly");
    const double want_low = 10.0 * (1.0 - exp(-(1.0 / 60) / native_mouse_smooth_window(20)));
    Test_Check(NEAR(first_low, want_low), "the first frame follows the exponential of the stated window");
}

static void order(void)
{
    /* Acceleration comes before smoothing, the ratio comes last. */
    NativeMouseState state = {0};
    NativeMouseTune tune = {.vertical_ratio = 50, .acceleration = 1, .accel_strength = 100, .smoothing = 50};
    const double dt = 1.0 / 60;
    const double speed = sqrt(30.0 * 30.0 + 40.0 * 40.0) / dt;
    const double gain = native_mouse_accel_gain(100, speed);
    const double alpha = 1.0 - exp(-dt / native_mouse_smooth_window(50));
    const NativeMouseLook out = native_mouse_process(&state, &tune, 30.0, 40.0, dt);
    Test_Check(NEAR(out.x, alpha * 30.0 * gain), "x is accelerated then smoothed");
    Test_Check(NEAR(out.y, alpha * 40.0 * gain * 0.5), "y is accelerated, smoothed, then scaled by the ratio");
}

/* A long frame keeps its real length. It is not cut to zero, so the motion of the frame is smoothed over its own time. */
static void frame_time(void)
{
    Test_Check(native_mouse_frame_seconds(0, 5000000000ull) == 0.0, "the first reading has no previous frame");
    Test_Check(native_mouse_frame_seconds(5000000000ull, 5000000000ull) == 0.0, "a clock that did not advance is no frame");
    Test_Check(NEAR(native_mouse_frame_seconds(1000000000ull, 1016666667ull), 1.0 / 60), "a normal frame is its elapsed time");
    Test_Check(NEAR(native_mouse_frame_seconds(1000000000ull, 3000000000ull), 2.0), "a two second hitch is two seconds, not zero");

    NativeMouseState state = {0};
    NativeMouseTune tune = factory();
    tune.smoothing = 100;
    const NativeMouseLook out =
        native_mouse_process(&state, &tune, 10.0, 0.0, native_mouse_frame_seconds(1000000000ull, 3000000000ull));
    Test_Check(out.x > 9.99, "the motion of a long frame passes at once once the window has long elapsed");
}

static void sensitivity_scale(void)
{
    Test_Check(NEAR(native_mouse_sensitivity_scale(1), 0.1), "minimum sensitivity is 0.1");
    Test_Check(NEAR(native_mouse_sensitivity_scale(4), 0.4), "3200 DPI fine step 0.4");
    Test_Check(NEAR(native_mouse_sensitivity_scale(8), 0.8), "1600 DPI fine step 0.8");
    Test_Check(NEAR(native_mouse_sensitivity_scale(15), 1.5), "800 DPI fine step 1.5");
    Test_Check(NEAR(native_mouse_sensitivity_scale(80), 8.0), "factory default 80 equals 8.0");
    Test_Check(NEAR(native_mouse_sensitivity_scale(320), 32.0), "maximum sensitivity 320 equals 32.0");
    Test_Check(NEAR(native_mouse_sensitivity_scale(0), 0.1), "below minimum clamps to 0.1");
    Test_Check(NEAR(native_mouse_sensitivity_scale(999), 32.0), "above maximum clamps to 32.0");
}

/* Raw On with acceleration off and smoothing 0 is a crisp 1 to 1 linear delta: what the mouse moved in a frame is what
   the look gets, and the same motion adds up to the same total at 60 Hz and at 165 Hz. No joystick damping, no clamp. */
static void raw_one_to_one(void)
{
    const double rates[] = {60.0, 165.0};
    const double speeds[] = {40.0, 900.0, 6000.0}; /* counts per second: slow, normal, flick */
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        for (size_t s = 0; s < sizeof speeds / sizeof *speeds; ++s) {
            NativeMouseState state = {0};
            const NativeMouseTune tune = factory();
            const double dt = 1.0 / rates[r];
            const int frames = (int)rates[r]; /* one second */
            double in_total = 0, out_total = 0;
            int exact = 1;
            for (int i = 0; i < frames; ++i) {
                const double dx = speeds[s] * dt * (i % 2 ? 0.5 : 1.5), dy = -dx * 0.25;
                const NativeMouseLook out = native_mouse_process(&state, &tune, dx, dy, dt);
                exact &= out.x == dx && out.y == dy;
                in_total += dx;
                out_total += out.x;
            }
            Test_Check(exact, "every frame comes out equal to what went in");
            Test_Check(out_total == in_total, "the total is the sum of the deltas");
            /* A stop is a stop: the next frame with no motion adds nothing, so there is no coast. */
            const NativeMouseLook rest = native_mouse_process(&state, &tune, 0, 0, dt);
            Test_Check(rest.x == 0 && rest.y == 0, "no motion gives no turn, no tail");
        }
        /* The turn is linear in the motion: twice the counts is twice the turn, a sign flip is a flip. */
        NativeMouseState state = {0};
        const NativeMouseTune tune = factory();
        const double dt = 1.0 / rates[r];
        const NativeMouseLook one = native_mouse_process(&state, &tune, 3.0, 2.0, dt);
        const NativeMouseLook two = native_mouse_process(&state, &tune, 6.0, 4.0, dt);
        const NativeMouseLook back = native_mouse_process(&state, &tune, -3.0, -2.0, dt);
        Test_Check(two.x == 2 * one.x && two.y == 2 * one.y, "twice the counts is twice the turn");
        Test_Check(back.x == -one.x && back.y == -one.y, "reversed counts reverse the turn");
    }
    /* One second of the same motion gives the same total at both rates. */
    double total[2] = {0, 0};
    for (int r = 0; r < 2; ++r) {
        NativeMouseState state = {0};
        const NativeMouseTune tune = factory();
        const int frames = (int)rates[r];
        for (int i = 0; i < frames; ++i)
            total[r] += native_mouse_process(&state, &tune, 1200.0 / frames, 0, 1.0 / rates[r]).x;
    }
    Test_Check(NEAR(total[0], 1200.0) && NEAR(total[1], 1200.0), "a second of motion is the same turn at 60 and 165 Hz");
}

/* Raw On delivers fractional counts. The integer stick path must not drop the fraction of each event. */
static void fractional_counts(void)
{
    const double rates[] = {60.0, 165.0};
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        double remainder = 0;
        int whole = 0;
        /* 0.4 counts per frame is slower than one count a frame, as a slow raw glide is at 165 Hz. */
        const int frames = (int)rates[r];
        for (int i = 0; i < frames; ++i) whole += native_mouse_whole_counts(&remainder, 0.4);
        Test_Check(whole + remainder > 0.4 * frames - 1e-9 && whole + remainder < 0.4 * frames + 1e-9,
                   "no fractional motion is lost");
        Test_Check(whole == (int)floor(0.4 * frames + 1e-9), "the whole counts that were reached are given");
        double neg = 0;
        int back = 0;
        for (int i = 0; i < frames; ++i) back += native_mouse_whole_counts(&neg, -0.4);
        Test_Check(back == -whole, "left and right are symmetric");
    }
    double remainder = 0;
    Test_Check(native_mouse_whole_counts(&remainder, 5.0) == 5 && remainder == 0, "whole counts pass through");
    Test_Check(native_mouse_whole_counts(&remainder, 0.0) == 0, "no motion is no count");
}

int main(void)
{
    raw_one_to_one();
    fractional_counts();
    sensitivity_scale();
    frame_time();
    off_is_exactly_one();
    accel_curve();
    vertical_ratio();
    smoothing();
    order();
    puts("native_mouse ok");
    return 0;
}
