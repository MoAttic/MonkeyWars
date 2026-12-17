/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Enhanced Menus colour grade (n64c_menu_grade.h). Plain float maths on one colour at a time. */
#include "n64c_menu_grade.h"
#include <math.h>

/* The values, with the reason for each. The cartridge menus read faded: low contrast and flat colour. A third more
 * saturation and a touch of contrast lift them without changing what is shown. Every colour takes the same grade:
 * nothing here guesses what a colour is from its hue. Greys, white and black keep their place: saturation of zero
 * stays zero and black stays black. */
static const N64cMenuGrade grade_default = {
    .saturation = 1300,
    .contrast = 1120,
    .lift = 20,
};

const N64cMenuGrade *n64c_menu_grade_default(void) { return &grade_default; }

static float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

void n64c_menu_grade_rgb(const N64cMenuGrade *g, uint8_t rgb[3])
{
    const float r = rgb[0] / 255.0f, gr = rgb[1] / 255.0f, b = rgb[2] / 255.0f;
    const float hi = fmaxf(r, fmaxf(gr, b)), lo = fminf(r, fminf(gr, b)), span = hi - lo;
    float hue = 0.0f;
    if (span > 0.0f) {
        if (hi == r) hue = fmodf((gr - b) / span, 6.0f);
        else if (hi == gr) hue = (b - r) / span + 2.0f;
        else hue = (r - gr) / span + 4.0f;
        hue *= 60.0f;
        if (hue < 0.0f) hue += 360.0f;
    }
    float sat = hi > 0.0f ? span / hi : 0.0f, val = hi;
    if (span > 0.0f)
        sat = clamp01(sat * (float)g->saturation / 1000.0f);
    val = clamp01((val - 0.5f) * (float)g->contrast / 1000.0f + 0.5f + (float)g->lift / 1000.0f);
    const float c = val * sat, h6 = hue / 60.0f;
    const float x = c * (1.0f - fabsf(fmodf(h6, 2.0f) - 1.0f)), m = val - c;
    float out[3];
    switch ((int)h6) {
    case 0: out[0] = c; out[1] = x; out[2] = 0; break;
    case 1: out[0] = x; out[1] = c; out[2] = 0; break;
    case 2: out[0] = 0; out[1] = c; out[2] = x; break;
    case 3: out[0] = 0; out[1] = x; out[2] = c; break;
    case 4: out[0] = x; out[1] = 0; out[2] = c; break;
    default: out[0] = c; out[1] = 0; out[2] = x; break;
    }
    for (int i = 0; i < 3; i++)
        rgb[i] = (uint8_t)(clamp01(out[i] + m) * 255.0f + 0.5f);
}

uint32_t n64c_menu_grade_rgba(const N64cMenuGrade *g, uint32_t rgba)
{
    uint8_t rgb[3] = {(uint8_t)(rgba >> 24), (uint8_t)(rgba >> 16), (uint8_t)(rgba >> 8)};
    n64c_menu_grade_rgb(g, rgb);
    return (uint32_t)rgb[0] << 24 | (uint32_t)rgb[1] << 16 | (uint32_t)rgb[2] << 8 | (rgba & 0xFF);
}

uint16_t n64c_menu_grade_5551(const N64cMenuGrade *g, uint16_t texel)
{
    /* Widen each 5-bit channel to 8 bits by replicating its top bits, as the RDP does. */
    uint8_t rgb[3];
    for (int i = 0; i < 3; i++) {
        const unsigned five = texel >> (11 - 5 * i) & 31;
        rgb[i] = (uint8_t)(five << 3 | five >> 2);
    }
    n64c_menu_grade_rgb(g, rgb);
    return (uint16_t)((rgb[0] >> 3) << 11 | (rgb[1] >> 3) << 6 | (rgb[2] >> 3) << 1 | (texel & 1));
}
