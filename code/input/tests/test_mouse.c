/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "input/in_mouse.h"

#include <math.h>

#include "test_check.h"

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
        const NativeMouseLook out = IN_MouseProcess(&tune, 8.0, -8.0);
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
    Test_Check(NEAR(IN_MouseSensitivityScale(0), 0.1), "below minimum clamps to 0.1");
    Test_Check(NEAR(IN_MouseSensitivityScale(999), 32.0), "above maximum clamps to 32.0");
}

/* Raw On is a crisp 1 to 1 linear delta: what the mouse moved in a frame is what the look gets, and the same motion adds
   up to the same total at 60 Hz and at 165 Hz. No joystick damping, no clamp, no tail. */
static void raw_one_to_one(void)
{
    const double rates[] = {37.0, 60.0, 165.0, 984.0};
    const double speeds[] = {40.0, 900.0, 6000.0}; /* counts per second: slow, normal, flick */
    const IN_MouseTune tune = factory();
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        for (size_t s = 0; s < sizeof speeds / sizeof *speeds; ++s) {
            const double dt = 1.0 / rates[r];
            const int frames = (int)rates[r]; /* one second */
            double in_total = 0, out_total = 0;
            int exact = 1;
            for (int i = 0; i < frames; ++i) {
                const double dx = speeds[s] * dt * (i % 2 ? 0.5 : 1.5), dy = -dx * 0.25;
                const NativeMouseLook out = IN_MouseProcess(&tune, dx, dy);
                exact &= out.x == dx && out.y == dy;
                in_total += dx;
                out_total += out.x;
            }
            Test_Check(exact, "every frame comes out equal to what went in");
            Test_Check(out_total == in_total, "the total is the sum of the deltas");
            const NativeMouseLook rest = IN_MouseProcess(&tune, 0, 0);
            Test_Check(rest.x == 0 && rest.y == 0, "no motion gives no turn, no tail");
        }
        const NativeMouseLook one = IN_MouseProcess(&tune, 3.0, 2.0);
        const NativeMouseLook two = IN_MouseProcess(&tune, 6.0, 4.0);
        const NativeMouseLook back = IN_MouseProcess(&tune, -3.0, -2.0);
        Test_Check(two.x == 2 * one.x && two.y == 2 * one.y, "twice the counts is twice the turn");
        Test_Check(back.x == -one.x && back.y == -one.y, "reversed counts reverse the turn");
    }
    double total[2] = {0, 0};
    const double pair[2] = {60.0, 165.0};
    for (int r = 0; r < 2; ++r) {
        const int frames = (int)pair[r];
        for (int i = 0; i < frames; ++i)
            total[r] += IN_MouseProcess(&tune, 1200.0 / frames, 0).x;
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
        for (int i = 0; i < frames; ++i) whole += IN_MouseWholeCounts(&remainder, 0.4);
        Test_Check(whole + remainder > 0.4 * frames - 1e-9 && whole + remainder < 0.4 * frames + 1e-9,
                   "no fractional motion is lost");
        Test_Check(whole == (int)floor(0.4 * frames + 1e-9), "the whole counts that were reached are given");
        double neg = 0;
        int back = 0;
        for (int i = 0; i < frames; ++i) back += IN_MouseWholeCounts(&neg, -0.4);
        Test_Check(back == -whole, "left and right are symmetric");
    }
    double remainder = 0;
    Test_Check(IN_MouseWholeCounts(&remainder, 5.0) == 5 && remainder == 0, "whole counts pass through");
    Test_Check(IN_MouseWholeCounts(&remainder, 0.0) == 0, "no motion is no count");
}

int main(void)
{
    raw_one_to_one();
    fractional_counts();
    sensitivity_scale();
    vertical_ratio();
    puts("native_mouse ok");
    return 0;
}
