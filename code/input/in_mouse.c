/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_mouse.h"
#include "input/in_ranges.h"

double IN_MouseSensitivityScale(int sensitivity)
{
    if (sensitivity < IN_RANGE_MOUSE_SENSITIVITY_MIN) sensitivity = IN_RANGE_MOUSE_SENSITIVITY_MIN;
    if (sensitivity > IN_RANGE_MOUSE_SENSITIVITY_MAX) sensitivity = IN_RANGE_MOUSE_SENSITIVITY_MAX;
    return (double)sensitivity / (double)IN_RANGE_MOUSE_SENSITIVITY_SCALE;
}

/* The look is the count itself times two plain factors, linear: no clamp, no decay and no stick curve. The console stick
 * damping (state7EC, Graphu64_DecayToZero) is never applied to it. The ratio is divided first, so 100 is exactly 1. */
NativeMouseLook IN_MouseUnits(const IN_MouseTune *tune, int sensitivity, bool invert, double dx, double dy)
{
    const double scale = IN_MouseSensitivityScale(sensitivity);
    const double ratio = (double)tune->vertical_ratio / 100.0;
    return (NativeMouseLook){dx * scale, dy * ratio * scale * (invert ? -1.0 : 1.0)};
}
