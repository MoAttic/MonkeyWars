/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The console shade math. See n64c_shade.h. */
#include "n64c_shade.h"
#include <math.h>

#define TWO_PI 6.283185307179586

static double clamp_d(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

double n64c_shade_vignette(double xx, double yy)
{
    const double a = xx * 0.85;
    const double b = yy * 1.05;
    return exp(-(a * a + b * b) * 1.45);
}

void n64c_shade_backdrop(double xx, double yy, double rgb[3])
{
    const double vig = n64c_shade_vignette(xx, yy);
    rgb[0] = (6.0 + 18.0 * vig) / 255.0;
    rgb[1] = (6.0 + 16.0 * vig) / 255.0;
    rgb[2] = (7.0 + 14.0 * vig) / 255.0;
}

double n64c_shade_scan_bands(double glass_h)
{
    /* clamp(110, 24, glass_h * 0.42): the pane's own height limits the bands, a short pane keeps a floor of 24. */
    const double limit = glass_h * 0.42;
    return clamp_d(110.0, 24.0, limit < 24.0 ? 24.0 : limit);
}

void n64c_shade_amber_glass(double v, double glass_h, double vig, const double rock[3], double out[3])
{
    const double wave = 0.5 + 0.5 * sin(v * n64c_shade_scan_bands(glass_h) * TWO_PI);
    const double scan = 0.55 + 0.45 * wave;
    out[0] = clamp_d(rock[0] * 0.52 * scan + (46.0 / 255.0) * wave * vig, 0.0, 1.0);
    out[1] = clamp_d(rock[1] * 0.40 * scan + (28.0 / 255.0) * wave * vig, 0.0, 1.0);
    out[2] = clamp_d(rock[2] * 0.22 * scan + (5.0 / 255.0) * wave * vig, 0.0, 1.0);
}

double n64c_shade_sheen(double u, double v, double dt_phase)
{
    const double x = (u * 0.75 + v * 0.45 - dt_phase) * 5.2;
    return exp(-(x * x)) * 0.30;
}

double n64c_shade_pulse(double t_sec)
{
    return 0.55 + 0.45 * sin(t_sec * 3.4);
}
