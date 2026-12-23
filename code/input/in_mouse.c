/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_mouse.h"
#include "input/in_ranges.h"

#include <math.h>

double IN_MouseSensitivityScale(int sensitivity)
{
    if (sensitivity < IN_RANGE_MOUSE_SENSITIVITY_MIN) sensitivity = IN_RANGE_MOUSE_SENSITIVITY_MIN;
    if (sensitivity > IN_RANGE_MOUSE_SENSITIVITY_MAX) sensitivity = IN_RANGE_MOUSE_SENSITIVITY_MAX;
    return (double)sensitivity / (double)IN_RANGE_MOUSE_SENSITIVITY_SCALE;
}

/* Raw input delivers fractional counts, often under one a frame at a high refresh rate. A cast to int drops every one of
 * them, so a slow raw glide stood still and then lurched like a stick. The carry keeps the fraction until it adds up. */
int IN_MouseWholeCounts(double *remainder, double delta)
{
    const double sum = *remainder + delta;
    const double whole = trunc(sum);
    *remainder = sum - whole;
    return (int)whole;
}

/* Feel kept: the look is the delta itself, 1 to 1 and linear. There is no clamp, no decay and no stick curve on this
 * path. The console stick damping (state7EC, Graphu64_DecayToZero) is never applied to it. */
NativeMouseLook IN_MouseProcess(const IN_MouseTune *tune, double dx, double dy)
{
    /* A ratio of 100 is the delta itself: multiplying and dividing by 100 would round it. */
    return (NativeMouseLook){dx, tune->vertical_ratio == 100 ? dy : dy * (double)tune->vertical_ratio / 100.0};
}
