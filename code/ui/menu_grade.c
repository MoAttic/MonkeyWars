/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "menu_grade.h"

#include <math.h>

/* Clamps to 0 to 1. A value that is not a number is 0. */
static float clamp01(float v)
{
    return !(v > 0.0f) ? 0.0f : v > 1.0f ? 1.0f : v;
}

void menu_grade_rgb(uint8_t rgb[3])
{
    if (!rgb)
        return;
    const float r = (float)rgb[0] / 255.0f, g = (float)rgb[1] / 255.0f, b = (float)rgb[2] / 255.0f;
    const float hi = fmaxf(r, fmaxf(g, b)), lo = fminf(r, fminf(g, b)), span = hi - lo;
    float hue = 0.0f;
    if (span > 0.0f) {
        if (hi == r)
            hue = fmodf((g - b) / span, 6.0f);
        else if (hi == g)
            hue = (b - r) / span + 2.0f;
        else
            hue = (r - g) / span + 4.0f;
        hue *= 60.0f;
        if (hue < 0.0f)
            hue += 360.0f;
    }
    float sat = hi > 0.0f ? span / hi : 0.0f;
    if (span > 0.0f)
        sat = clamp01(sat * (float)MENU_GRADE_SATURATION / 1000.0f);
    const float val = clamp01((hi - 0.5f) * (float)MENU_GRADE_CONTRAST / 1000.0f + 0.5f + (float)MENU_GRADE_LIFT / 1000.0f);
    const float c = val * sat, h6 = hue / 60.0f;
    const float x = c * (1.0f - fabsf(fmodf(h6, 2.0f) - 1.0f)), m = val - c;
    float out[3];
    switch ((int)h6) {
    case 0: out[0] = c; out[1] = x; out[2] = 0.0f; break;
    case 1: out[0] = x; out[1] = c; out[2] = 0.0f; break;
    case 2: out[0] = 0.0f; out[1] = c; out[2] = x; break;
    case 3: out[0] = 0.0f; out[1] = x; out[2] = c; break;
    case 4: out[0] = x; out[1] = 0.0f; out[2] = c; break;
    default: out[0] = c; out[1] = 0.0f; out[2] = x; break;
    }
    for (int i = 0; i < 3; i++)
        rgb[i] = (uint8_t)(clamp01(out[i] + m) * 255.0f + 0.5f);
}

void menu_grade_image(uint8_t *rgba, size_t texels)
{
    if (!rgba || texels > SIZE_MAX / 4u)
        return; /* no picture, or more texels than a buffer can hold */
    for (size_t i = 0; i < texels; i++)
        menu_grade_rgb(rgba + 4u * i);
}

/** The light of one axis: 0 at the edge, 1 from the band inward, smooth between. */
static float axis_lit(float edge_px, float band_px)
{
    const float t = clamp01(edge_px / fmaxf(band_px, 1e-4f));
    return 1.0f - (1.0f - t) * (1.0f - t);
}

float menu_shadow_light(float x, float y, float width, float height)
{
    if (!isfinite(x) || !isfinite(y) || !isfinite(width) || !isfinite(height))
        return 1.0f; /* no window position to darken: a NaN or an infinity never reaches the picture */
    const float w = fmaxf(width, 1.0f), h = fmaxf(height, 1.0f);
    const float band = (float)MENU_SHADOW_BAND / 100.0f * fminf(w, h);
    const float lx = axis_lit(fminf(clamp01(x / w), 1.0f - clamp01(x / w)) * w, band);
    const float ly = axis_lit(fminf(clamp01(y / h), 1.0f - clamp01(y / h)) * h, band);
    return 1.0f - (float)MENU_SHADOW_STRENGTH / 100.0f * (1.0f - lx * ly);
}

void menu_shadow_image(uint8_t *rgba)
{
    enum { SIZE = 2 * MENU_SHADOW_EDGE + MENU_SHADOW_CORE };
    if (!rgba)
        return;
    for (int y = 0; y < SIZE; y++) {
        const int dy = y < MENU_SHADOW_EDGE ? y : (y >= SIZE - MENU_SHADOW_EDGE ? SIZE - 1 - y : MENU_SHADOW_EDGE);
        const float ly = axis_lit((float)dy + 0.5f, (float)MENU_SHADOW_EDGE);
        for (int x = 0; x < SIZE; x++) {
            const int dx = x < MENU_SHADOW_EDGE ? x : (x >= SIZE - MENU_SHADOW_EDGE ? SIZE - 1 - x : MENU_SHADOW_EDGE);
            const float lx = axis_lit((float)dx + 0.5f, (float)MENU_SHADOW_EDGE);
            const float dark = (float)MENU_SHADOW_STRENGTH / 100.0f * (1.0f - lx * ly);
            uint8_t *p = rgba + 4u * ((size_t)y * SIZE + (size_t)x);
            p[0] = p[1] = p[2] = 0;
            p[3] = (uint8_t)(clamp01(dark) * 255.0f + 0.5f);
        }
    }
}
