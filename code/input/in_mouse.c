/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_mouse.h"

#include <math.h>

#include "input/in_ranges.h"

double IN_MouseSensitivityScale(int sensitivity)
{
    if (sensitivity < IN_RANGE_MOUSE_SENSITIVITY_MIN) sensitivity = IN_RANGE_MOUSE_SENSITIVITY_MIN;
    if (sensitivity > IN_RANGE_MOUSE_SENSITIVITY_MAX) sensitivity = IN_RANGE_MOUSE_SENSITIVITY_MAX;
    return (double)sensitivity / (double)IN_RANGE_MOUSE_SENSITIVITY_SCALE;
}

/* The look is the count itself times two plain factors, linear: no clamp, no decay and no stick curve. The console stick
 * damping (state7EC, Graphu64_DecayToZero) is never applied to it. The ratio is divided first, so 100 is exactly 1.
 * A sample that is not finite, before or after scaling, turns nothing, so no NaN or infinity reaches the look angles. */
NativeMouseLook IN_MouseUnits(const IN_MouseTune *tune, int sensitivity, bool invert, double dx, double dy)
{
    const NativeMouseLook still = {0.0, 0.0};
    if (!tune)
        return still;
    const double scale = IN_MouseSensitivityScale(sensitivity);
    const double ratio = (double)tune->vertical_ratio / 100.0;
    const NativeMouseLook out = {dx * scale, dy * ratio * scale * (invert ? -1.0 : 1.0)};
    return isfinite(out.x) && isfinite(out.y) ? out : still;
}
