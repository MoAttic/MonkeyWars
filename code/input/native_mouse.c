/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_mouse.h"
#include "../../shim/core/n64c_ranges.h"

#include <math.h>

#define ACCEL_KNEE_SPEED 2000.0 /* counts per second that add the full strength to the gain */
#define ACCEL_SPEED_CAP 2.0
#define SMOOTH_FULL_WINDOW 0.050

double native_mouse_sensitivity_scale(int sensitivity)
{
    if (sensitivity < N64C_RANGE_MOUSE_SENSITIVITY_MIN) sensitivity = N64C_RANGE_MOUSE_SENSITIVITY_MIN;
    if (sensitivity > N64C_RANGE_MOUSE_SENSITIVITY_MAX) sensitivity = N64C_RANGE_MOUSE_SENSITIVITY_MAX;
    return (double)sensitivity / (double)N64C_RANGE_MOUSE_SENSITIVITY_SCALE;
}

double native_mouse_accel_gain(int strength, double speed)
{
    if (strength <= 0 || !(speed > 0)) return 1.0;
    double ratio = speed / ACCEL_KNEE_SPEED;
    if (ratio > ACCEL_SPEED_CAP) ratio = ACCEL_SPEED_CAP;
    return 1.0 + (double)strength / 100.0 * ratio;
}

double native_mouse_smooth_window(int percent)
{
    if (percent <= 0) return 0.0;
    if (percent > 100) percent = 100;
    return (double)percent / 100.0 * SMOOTH_FULL_WINDOW;
}

double native_mouse_frame_seconds(unsigned long long previous_ns, unsigned long long now_ns)
{
    return previous_ns && now_ns > previous_ns ? (double)(now_ns - previous_ns) / 1e9 : 0.0;
}

/* Raw input delivers fractional counts, often under one a frame at a high refresh rate. A cast to int drops every one of
 * them, so a slow raw glide stood still and then lurched like a stick. The carry keeps the fraction until it adds up. */
int native_mouse_whole_counts(double *remainder, double delta)
{
    const double sum = *remainder + delta;
    const double whole = trunc(sum);
    *remainder = sum - whole;
    return (int)whole;
}

/* Feel kept: with acceleration off and smoothing 0 the look is the delta itself, 1 to 1 and linear. There is no clamp, no
 * decay and no stick curve on this path. The N64 stick damping (state7EC, Graphu64_DecayToZero) is never applied to it. */
NativeMouseLook native_mouse_process(NativeMouseState *state, const NativeMouseTune *tune, double dx, double dy,
                                 double seconds)
{
    if (tune->acceleration && seconds > 0) {
        const double gain = native_mouse_accel_gain(tune->accel_strength, sqrt(dx * dx + dy * dy) / seconds);
        dx *= gain;
        dy *= gain;
    }
    const double window = native_mouse_smooth_window(tune->smoothing);
    if (window > 0 && seconds > 0) {
        const double alpha = 1.0 - exp(-seconds / window);
        state->x += alpha * (dx - state->x);
        state->y += alpha * (dy - state->y);
        dx = state->x;
        dy = state->y;
    } else {
        state->x = state->y = 0;
    }
    /* A ratio of 100 is the delta itself: multiplying and dividing by 100 would round it. */
    return (NativeMouseLook){dx, tune->vertical_ratio == 100 ? dy : dy * (double)tune->vertical_ratio / 100.0};
}
