/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The veil of character select.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "ui/ui_shade.h"

/** The width of a veil. It is one row, stretched down its box. */
constexpr int VEIL_TEXELS = 256;
/** The warm stone a veil blends toward. It takes the amber of a border down and grey. */
static const uint8_t k_veil_colour[3] = {19, 17, 12};

/** Holds a value to 0 and 1. */
static float unit(float value) {
    return fminf(fmaxf(value, 0.0f), 1.0f);
}

float UI_ShadeVeilAlpha(float u) {
    const float out = unit(u);
    /* It eases out of the border it shares with the grid over the first 6 in 100 of the way, and stops at 0.83, which leaves
     * 45 in 100 of an amber border at the console. */
    return unit(out / 0.06f) * fminf(0.38f + 0.53f * powf(out, 1.25f), 0.83f);
}

/** Draws a veil, clear at the side of the grid. */
static void draw_veil(uint8_t *rgba, bool left) {
    for (int i = 0; i < VEIL_TEXELS; i++) {
        const float across = ((float)i + 0.5f) / (float)VEIL_TEXELS;
        const float out = left ? 1.0f - across : across;
        uint8_t *texel = rgba + 4 * (size_t)i;
        memcpy(texel, k_veil_colour, 3);
        texel[3] = (uint8_t)lroundf(255.0f * UI_ShadeVeilAlpha(out));
    }
}

int UI_ShadeCompose(const char *key, uint8_t **rgba, uint32_t *width, uint32_t *height) {
    const bool left = strcmp(key, UI_SHADE_VEIL_LEFT) == 0;
    if (!left && strcmp(key, UI_SHADE_VEIL_RIGHT) != 0) {
        return MOTECH_ERR_NOT_FOUND;
    }
    uint8_t *pixels = calloc(VEIL_TEXELS, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    draw_veil(pixels, left);
    *rgba = pixels;
    *width = VEIL_TEXELS;
    *height = 1;
    return MOTECH_OK;
}
