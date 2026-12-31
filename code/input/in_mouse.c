/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_mouse.h"

#include <math.h>

#include "input/in_ranges.h"

/* The speed in counts a second at which the gain has grown its most, and the most times it grows by the strength. */
static const double k_accel_full = 4000.0;
static const double k_accel_most = 2.0;
/* The shortest time a speed is measured over, one tick in seconds. */
static const double k_accel_window = 1.0 / 60.0;
/* The window of full smoothing in seconds. */
static const double k_smooth_window = 0.025;

double IN_MouseSensitivityScale(int sensitivity)
{
    if (sensitivity < IN_RANGE_MOUSE_SENSITIVITY_MIN) sensitivity = IN_RANGE_MOUSE_SENSITIVITY_MIN;
    if (sensitivity > IN_RANGE_MOUSE_SENSITIVITY_MAX) sensitivity = IN_RANGE_MOUSE_SENSITIVITY_MAX;
    return (double)sensitivity / (double)IN_RANGE_MOUSE_SENSITIVITY_SCALE;
}

double IN_MouseAccelGain(int strength, double speed)
{
    if (strength <= 0 || !(speed > 0.0)) return 1.0;
    /* Flat at both ends, so a slow aim keeps the count nearly as it is and the gain has no corner at any speed. */
    const double t = fmin(speed / k_accel_full, 1.0);
    return 1.0 + (double)strength / 100.0 * k_accel_most * t * t * (3.0 - 2.0 * t);
}

double IN_MouseSmoothWindow(int percent)
{
    if (percent < 0)
        percent = 0;
    const int bounded = percent > 100 ? 100 : percent;
    return (double)bounded / 100.0 * k_smooth_window;
}

NativeMouseLook IN_MouseShape(IN_MouseFilter *filter, const IN_MouseTune *tune, double dx, double dy, double seconds)
{
    const bool missing = !filter || !tune;
    const bool numbers = isfinite(dx) && isfinite(dy);
    if (missing || !numbers) {
        if (filter)
            *filter = (IN_MouseFilter){0};
        return (NativeMouseLook){0.0, 0.0};
    }
    const bool timed = isfinite(seconds) && seconds > 0.0;
    if (tune->acceleration && timed) {
        const double speed = hypot(dx, dy) / fmax(seconds, k_accel_window);
        filter->gain = fmax(filter->gain, IN_MouseAccelGain(tune->accel_strength, speed));
        dx *= filter->gain;
        dy *= filter->gain;
    }
    const double window = IN_MouseSmoothWindow(tune->smoothing);
    if (!(window > 0.0) || !timed) {
        /* What an earlier read held back comes out with this one, so a switch to raw loses no motion. */
        const NativeMouseLook out = {dx + filter->x, dy + filter->y};
        filter->x = filter->y = 0.0;
        return out;
    }
    const double held_x = filter->x + dx, held_y = filter->y + dy;
    const double share = 1.0 - exp(-seconds / window);
    const NativeMouseLook out = {held_x * share, held_y * share};
    filter->x = held_x - out.x;
    filter->y = held_y - out.y;
    return out;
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
