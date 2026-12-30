/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The veil of character select and the tab of a grid that scrolls.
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

/* ---- the tab ----------------------------------------------------------------------------------------------------------
 * It is drawn in cells of the menu grid, about a line of the console each: x runs from the edge under the steel toward the grid
 * and y down from the top of the tab. Every edge is as soft as a cell, as in a picture of 240 lines, and every cell row has a
 * scanline. */

/** The texels of a cell, enough to hold a scanline in each. */
constexpr int TAB_TEXELS = 4;
constexpr int TAB_COLUMNS = (UI_SHADE_TAB_WIDE + UI_SHADE_TAB_FADE) * TAB_TEXELS;
constexpr int TAB_ROWS = (UI_SHADE_TAB_HIGH + 2 * UI_SHADE_TAB_FADE) * TAB_TEXELS;
static constexpr float TAB_WIDE = (float)UI_SHADE_TAB_WIDE, TAB_HIGH = (float)UI_SHADE_TAB_HIGH, TAB_FADE = (float)UI_SHADE_TAB_FADE;
/** The cut of its two corners toward the grid, and the width of the bevel along its edge. */
static constexpr float TAB_CORNER = 3.5f, TAB_BEVEL = 1.0f;
/** The arrow: where its tip and its back stand, half its height and the dark groove around it. */
static constexpr float ARROW_TIP = 3.9f, ARROW_BACK = 8.5f, ARROW_HALF = 12.0f, ARROW_GROOVE = 0.7f;
/** How black the shadow is at the edge of the tab, and how much of its light a scanline takes. */
static constexpr float SHADOW = 0.4f, SCANLINE = 0.2f;
/** The strongest alpha of the glow on the tab around a lit arrow and of the glow on the glass, and how far the first reaches. */
static constexpr float GLOW_TAB = 0.55f, GLOW_GLASS = 0.4f, GLOW_REACH = 3.5f;

/** A colour with parts from 0 to 255. */
typedef struct Colour {
    float r, g, b;
} Colour;

/** The steel at the top and at the foot of the tab, its bevel in the light and in the shade, the groove, the arrow and its light. */
static constexpr Colour STEEL_TOP = {84.0f, 86.0f, 87.0f}, STEEL_FOOT = {54.0f, 56.0f, 58.0f}, BEVEL_LIT = {164.0f, 162.0f, 156.0f},
                        BEVEL_DARK = {24.0f, 24.0f, 25.0f}, GROOVE = {38.0f, 25.0f, 14.0f}, ARROW_TOP = {170.0f, 116.0f, 50.0f},
                        ARROW_FOOT = {128.0f, 86.0f, 38.0f}, LIT_TOP = {255.0f, 212.0f, 104.0f}, LIT_FOOT = {255.0f, 168.0f, 56.0f},
                        GLOW = {255.0f, 150.0f, 36.0f};

/** Goes a share of the way from one colour to another. */
static Colour mix(Colour from, Colour to, float share) {
    return (Colour){from.r + (to.r - from.r) * share, from.g + (to.g - from.g) * share, from.b + (to.b - from.b) * share};
}

/** Gives how much of a cell lies inside an edge that is a distance away, below 0 for inside. */
static float inside(float distance) {
    return unit(0.5f - distance);
}

/**
 * Measures the way to the edge of the tab.
 * @param x Cells from the edge under the steel.
 * @param y Cells from its top.
 * @return The distance, below 0 on the tab. The edge under the steel is none.
 */
static float tab_edge(float x, float y) {
    static constexpr float SLOPE = 0.70710678f;
    const float out = x - TAB_WIDE, past = fmaxf(-y, y - TAB_HIGH);
    return fmaxf(fmaxf(out, past), (out + past + TAB_CORNER) * SLOPE);
}

/**
 * Measures the way to the edge of the arrow, which points at the steel.
 * @param x Cells from the edge under the steel.
 * @param y Cells from the top of the tab.
 * @return The distance, below 0 on the arrow.
 */
static float arrow_edge(float x, float y) {
    static constexpr float LONG = ARROW_BACK - ARROW_TIP;
    const float aside = fabsf(y - 0.5f * TAB_HIGH);
    const float slope = (aside * LONG - (x - ARROW_TIP) * ARROW_HALF) / hypotf(LONG, ARROW_HALF);
    return fmaxf(x - ARROW_BACK, slope);
}

/** Gives the light a scanline leaves at a height: the lower half of each cell row is darker. */
static float scanline(float y) {
    return y - floorf(y) < 0.5f ? 1.0f : 1.0f - SCANLINE;
}

/** Writes a texel with straight alpha. */
static void put(uint8_t *texel, Colour colour, float light, float alpha) {
    texel[0] = (uint8_t)lroundf(255.0f * unit(colour.r * light / 255.0f));
    texel[1] = (uint8_t)lroundf(255.0f * unit(colour.g * light / 255.0f));
    texel[2] = (uint8_t)lroundf(255.0f * unit(colour.b * light / 255.0f));
    texel[3] = (uint8_t)lroundf(255.0f * unit(alpha));
}

/**
 * Draws a point of the tab at rest over its shadow.
 * @param texel Receives the texel.
 * @param x Cells from the edge under the steel.
 * @param y Cells from the top of the tab.
 */
static void draw_tab_at(uint8_t *texel, float x, float y) {
    const float edge = tab_edge(x, y), arrow = arrow_edge(x, y), down = unit(y / TAB_HIGH);
    /* The light comes from above, so the bevel is bright along the top and the side and dark along the foot. */
    const Colour bevel = mix(BEVEL_LIT, BEVEL_DARK, unit((y - TAB_HIGH + TAB_CORNER) / TAB_CORNER));
    Colour colour = mix(STEEL_TOP, STEEL_FOOT, down);
    colour = mix(colour, bevel, 0.9f * inside(-edge - TAB_BEVEL));
    colour = mix(colour, GROOVE, inside(arrow - ARROW_GROOVE));
    colour = mix(colour, mix(ARROW_TOP, ARROW_FOOT, down), inside(arrow));
    /* The bezel over the tab throws its shade on the first cells of it. */
    const float shade = 0.45f + 0.55f * unit((x - 2.0f) / 3.0f);

    const float on = inside(edge), clear = unit(1.0f - fmaxf(edge, 0.0f) / TAB_FADE);
    const float alpha = on + (1.0f - on) * SHADOW * clear * clear;
    put(texel, colour, alpha > 0.0f ? shade * scanline(y) * on / alpha : 0.0f, alpha);
}

/**
 * Draws a point of the light of a tab: the bright arrow, its glow on the steel and the glow on the glass.
 * @param texel Receives the texel.
 * @param x Cells from the edge under the steel.
 * @param y Cells from the top of the tab.
 */
static void draw_light_at(uint8_t *texel, float x, float y) {
    const float edge = tab_edge(x, y), arrow = arrow_edge(x, y), on = inside(edge);
    const float near = unit(1.0f - fmaxf(arrow, 0.0f) / GLOW_REACH), out = unit(1.0f - fmaxf(edge, 0.0f) / TAB_FADE);
    /* The glass glows beside the arrow and not along the whole tab. */
    const float beside = unit(1.4f - fabsf(y - 0.5f * TAB_HIGH) / (0.5f * TAB_HIGH));
    const float glow = on * GLOW_TAB * near * near + (1.0f - on) * GLOW_GLASS * out * out * beside;
    const float lit = inside(arrow), alpha = lit + (1.0f - lit) * glow;
    const Colour colour = mix(LIT_TOP, LIT_FOOT, unit(y / TAB_HIGH));
    put(texel, mix(GLOW, colour, alpha > 0.0f ? lit / alpha : 0.0f), scanline(y), alpha);
}

/**
 * Draws a picture of the tab.
 * @param rgba Receives TAB_COLUMNS by TAB_ROWS texels.
 * @param right Whether it is the tab of the right side, which is the left one turned around.
 * @param light Whether it is the light and not the tab.
 */
static void draw_tab(uint8_t *rgba, bool right, bool light) {
    for (int i = 0; i < TAB_COLUMNS * TAB_ROWS; i++) {
        const int column = i % TAB_COLUMNS, row = i / TAB_COLUMNS;
        const float x = ((float)(right ? TAB_COLUMNS - 1 - column : column) + 0.5f) / (float)TAB_TEXELS;
        const float y = ((float)row + 0.5f) / (float)TAB_TEXELS - TAB_FADE;
        (light ? draw_light_at : draw_tab_at)(rgba + 4 * (size_t)i, x, y);
    }
}

int UI_ShadeCompose(const char *key, uint8_t **rgba, uint32_t *width, uint32_t *height) {
    static const char *const keys[] = UI_SHADE_KEYS;
    constexpr int count = sizeof keys / sizeof keys[0];
    int at = 0;
    while (at < count && strcmp(key, keys[at]) != 0) {
        at++;
    }
    if (at == count) {
        return MOTECH_ERR_NOT_FOUND;
    }
    /* The keys come in pairs, the left one first: the veils, the tabs and the lights. */
    const bool veil = at < 2, right = at % 2 != 0;
    const int columns = veil ? VEIL_TEXELS : TAB_COLUMNS;
    const int rows = veil ? 1 : TAB_ROWS;
    uint8_t *pixels = calloc((size_t)columns * (size_t)rows, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    if (veil) {
        draw_veil(pixels, !right);
    } else {
        draw_tab(pixels, right, at >= 4);
    }
    *rgba = pixels;
    *width = (uint32_t)columns;
    *height = (uint32_t)rows;
    return MOTECH_OK;
}
