/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The veil of character select, the tab of a grid that scrolls, the tile behind a portrait, the glow of an icon, the fog of a map
 * and the dot of its ways.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"
#include "qcommon/com_curves.h"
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
constexpr int TAB_ROWS = (UI_SHADE_TAB_HIGH + 2 * UI_SHADE_TAB_FADE) * TAB_TEXELS;
static constexpr float TAB_HIGH = (float)UI_SHADE_TAB_HIGH, TAB_FADE = (float)UI_SHADE_TAB_FADE;
/** The width of the bevel along the edge of a tab and of the dark groove around its arrow. */
static constexpr float TAB_BEVEL = 1.0f, ARROW_GROOVE = 0.7f;

/** What tells the tab from the narrow one, in cells. */
typedef struct TabShape {
    int columns;     /* the width of the picture */
    float wide;      /* the width of the steel */
    float corner;    /* the cut of its two corners toward the grid */
    float tip, back; /* where the tip and the back of the arrow stand */
    float half;      /* half the height of the arrow */
    int way;         /* where the arrow points: 0 at the steel, -1 up, 1 down */
} TabShape;

static constexpr TabShape k_tab = {.columns = UI_SHADE_TAB_WIDE + UI_SHADE_TAB_FADE, .wide = (float)UI_SHADE_TAB_WIDE,
                                   .corner = 3.5f, .tip = 3.9f, .back = 8.5f, .half = 12.0f};
static constexpr TabShape k_narrow = {.columns = UI_SHADE_TAB_NARROW, .wide = (float)UI_SHADE_TAB_NARROW,
                                      .corner = 2.0f, .tip = 3.6f, .back = 6.4f, .half = 7.3f};
/** The tab with an arrow up or down: tip and back are then rows about its middle and half is half its width. */
static constexpr TabShape k_up = {.columns = UI_SHADE_TAB_WIDE + UI_SHADE_TAB_FADE, .wide = (float)UI_SHADE_TAB_WIDE,
                                  .corner = 3.5f, .tip = 2.6f, .back = -2.6f, .half = 3.8f, .way = -1};
static constexpr TabShape k_down = {.columns = UI_SHADE_TAB_WIDE + UI_SHADE_TAB_FADE, .wide = (float)UI_SHADE_TAB_WIDE,
                                    .corner = 3.5f, .tip = 2.6f, .back = -2.6f, .half = 3.8f, .way = 1};
/** The column the middle of an arrow up or down stands on. */
static constexpr float UPRIGHT_ARROW = 6.0f;
/** How black the shadow is at the edge of the tab, and how much of its light a scanline takes. */
static constexpr float SHADOW = 0.4f, SCANLINE = 0.2f;

/** A colour with parts from 0 to 255. */
typedef struct Colour {
    float r, g, b;
} Colour;

/** The steel at the top and at the foot of the tab, its bevel in the light and in the shade, the groove, the arrow and the lit one. */
static constexpr Colour STEEL_TOP = {84.0f, 86.0f, 87.0f}, STEEL_FOOT = {54.0f, 56.0f, 58.0f}, BEVEL_LIT = {164.0f, 162.0f, 156.0f},
                        BEVEL_DARK = {24.0f, 24.0f, 25.0f}, GROOVE = {38.0f, 25.0f, 14.0f}, ARROW_TOP = {170.0f, 116.0f, 50.0f},
                        ARROW_FOOT = {128.0f, 86.0f, 38.0f}, LIT_TOP = {255.0f, 212.0f, 104.0f}, LIT_FOOT = {255.0f, 168.0f, 56.0f};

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
 * @param tab Its shape.
 * @param x Cells from the edge under the steel.
 * @param y Cells from its top.
 * @return The distance, below 0 on the tab. The edge under the steel is none.
 */
static float tab_edge(const TabShape *tab, float x, float y) {
    static constexpr float SLOPE = 0.70710678f;
    const float out = x - tab->wide, past = fmaxf(-y, y - TAB_HIGH);
    return fmaxf(fmaxf(out, past), (out + past + tab->corner) * SLOPE);
}

/**
 * Measures the way to the edge of the arrow, which points at the steel.
 * @param tab The shape of its tab.
 * @param x Cells from the edge under the steel.
 * @param y Cells from the top of the tab.
 * @return The distance, below 0 on the arrow.
 */
static float arrow_edge(const TabShape *tab, float x, float y) {
    if (tab->way != 0) {
        /* The way from the middle of the tab toward the tip. */
        const float along = (float)tab->way * (y - 0.5f * TAB_HIGH), length = tab->tip - tab->back;
        const float slope = (fabsf(x - UPRIGHT_ARROW) * length - (tab->tip - along) * tab->half) / Com_Diagonal(length, tab->half);
        return fmaxf(tab->back - along, slope);
    }
    const float aside = fabsf(y - 0.5f * TAB_HIGH), length = tab->back - tab->tip;
    const float slope = (aside * length - (x - tab->tip) * tab->half) / Com_Diagonal(length, tab->half);
    return fmaxf(x - tab->back, slope);
}

/** Gives the light a scanline leaves at a height: the lower half of each cell row is darker. */
static float scanline(float y) {
    return y - floorf(y) < 0.5f ? 1.0f : 1.0f - SCANLINE;
}

/** Writes a texel with straight alpha. */
static void put(uint8_t *texel, Colour colour, float light, float alpha) {
    texel[0] = (uint8_t)Com_RoundPositive(255.0f * unit(colour.r * light / 255.0f));
    texel[1] = (uint8_t)Com_RoundPositive(255.0f * unit(colour.g * light / 255.0f));
    texel[2] = (uint8_t)Com_RoundPositive(255.0f * unit(colour.b * light / 255.0f));
    texel[3] = (uint8_t)Com_RoundPositive(255.0f * unit(alpha));
}

/**
 * Draws a point of the tab at rest over its shadow.
 * @param texel Receives the texel.
 * @param tab The shape of the tab.
 * @param x Cells from the edge under the steel.
 * @param y Cells from the top of the tab.
 */
static void draw_tab_at(uint8_t *texel, const TabShape *tab, float x, float y) {
    const float edge = tab_edge(tab, x, y), arrow = arrow_edge(tab, x, y), down = unit(y / TAB_HIGH);
    /* The light comes from above, so the bevel is bright along the top and the side and dark along the foot. */
    const Colour bevel = mix(BEVEL_LIT, BEVEL_DARK, unit((y - TAB_HIGH + tab->corner) / tab->corner));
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
 * Draws a point of the light of a tab: the bright arrow alone, with an edge one texel wide and no scanline.
 * @param texel Receives the texel.
 * @param tab The shape of the tab.
 * @param x Cells from the edge under the steel.
 * @param y Cells from the top of the tab.
 */
static void draw_light_at(uint8_t *texel, const TabShape *tab, float x, float y) {
    put(texel, mix(LIT_TOP, LIT_FOOT, unit(y / TAB_HIGH)), 1.0f, inside(arrow_edge(tab, x, y) * (float)TAB_TEXELS));
}

/**
 * Draws a picture of the tab.
 * @param rgba Receives TAB_ROWS rows of TAB_TEXELS texels for each column of the shape.
 * @param tab The shape of the tab.
 * @param right Whether it is the tab of the right side, which is the left one turned around.
 * @param light Whether it is the light and not the tab.
 */
static void draw_tab(uint8_t *rgba, const TabShape *tab, bool right, bool light) {
    const int columns = tab->columns * TAB_TEXELS;
    for (int i = 0; i < columns * TAB_ROWS; i++) {
        const int column = i % columns, row = i / columns;
        const float x = ((float)(right ? columns - 1 - column : column) + 0.5f) / (float)TAB_TEXELS;
        const float y = ((float)row + 0.5f) / (float)TAB_TEXELS - TAB_FADE;
        (light ? draw_light_at : draw_tab_at)(rgba + 4 * (size_t)i, tab, x, y);
    }
}

/* ---- the tile of a portrait --------------------------------------------------------------------------------------------
 * The portraits of the cartridge bring their background: a dark grey with a soft grain, two texels cut off each corner. The tile is that
 * background alone, for a portrait that brings none. */

/** The mean light of the tile, how far the grain moves it and how much darker its outer texels are. */
static constexpr float TILE_LIGHT = 45.0f, TILE_GRAIN = 26.0f, TILE_EDGE = 9.0f;
/** What red and blue have of that light: the grey is a little warm, as the stone of the cartridge is. */
static constexpr float TILE_RED = 1.05f, TILE_BLUE = 0.96f;
/** The texels of a blot of the grain, and its share beside the grain of single texels. */
constexpr int TILE_BLOT = 5;
static constexpr float TILE_BLOTS = 0.6f;
/** The texels cut off a corner along each side. */
constexpr int TILE_CORNER = 2;

/** Gives a value from 0 to 1 that looks drawn at random and is the same for a place on every run. */
static float noise_at(int x, int y) {
    uint32_t mixed = (uint32_t)x * 374761393U + (uint32_t)y * 668265263U;
    mixed = (mixed ^ mixed >> 13U) * 1274126177U;
    return (float)((mixed ^ mixed >> 16U) & 255U) / 255.0f;
}

/** Gives the soft blots of the grain at a texel, from 0 to 1. */
static float blot_at(int x, int y) {
    const int column = x / TILE_BLOT, row = y / TILE_BLOT;
    const float across = (float)(x % TILE_BLOT) / (float)TILE_BLOT, down = (float)(y % TILE_BLOT) / (float)TILE_BLOT;
    const float over = noise_at(column, row) * (1.0f - across) + noise_at(column + 1, row) * across;
    const float under = noise_at(column, row + 1) * (1.0f - across) + noise_at(column + 1, row + 1) * across;
    return over * (1.0f - down) + under * down;
}

/**
 * Makes the tile behind a portrait.
 * @param rgba Receives the pixels, which the caller frees.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int compose_portrait(uint8_t **rgba) {
    constexpr int WIDE = UI_SHADE_PORTRAIT_WIDE, HIGH = UI_SHADE_PORTRAIT_HIGH;
    uint8_t *pixels = calloc((size_t)WIDE * (size_t)HIGH, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    for (int i = 0; i < WIDE * HIGH; i++) {
        const int x = i % WIDE, y = i / WIDE;
        const int side = x < WIDE - 1 - x ? x : WIDE - 1 - x; /* the texels to the nearest side, and to the nearest end */
        const int end = y < HIGH - 1 - y ? y : HIGH - 1 - y;
        const float grain = TILE_BLOTS * blot_at(x, y) + (1.0f - TILE_BLOTS) * noise_at(x + WIDE, y + HIGH);
        const float edge = side == 0 || end == 0 ? TILE_EDGE : 0.0f;
        const float light = TILE_LIGHT + TILE_GRAIN * (grain - 0.5f) - edge;
        put(pixels + 4 * (size_t)i, (Colour){light * TILE_RED, light, light * TILE_BLUE}, 1.0f, side + end < TILE_CORNER ? 0.0f : 1.0f);
    }
    *rgba = pixels;
    return MOTECH_OK;
}

/* ---- the glow ----------------------------------------------------------------------------------------------------------- */

/** The yellow of the glow and its strongest alpha. */
static constexpr Colour GLOW_YELLOW = {255.0f, 176.0f, 48.0f};
static constexpr float GLOW_ALPHA = 0.62f;

/**
 * Makes the glow: whole in the middle and clear at the edge, with round corners. A clear texel is yellow too, so the filter blends no
 * other colour into it.
 * @param rgba Receives the pixels, which the caller frees.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int compose_glow(uint8_t **rgba) {
    constexpr int SIDE = UI_SHADE_GLOW_SIDE;
    uint8_t *pixels = calloc((size_t)SIDE * (size_t)SIDE, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    for (int i = 0; i < SIDE * SIDE; i++) {
        const int x = i % SIDE, y = i / SIDE;
        const int side = x < SIDE - 1 - x ? x : SIDE - 1 - x; /* the texels to the nearest side, and to the nearest end */
        const int end = y < SIDE - 1 - y ? y : SIDE - 1 - y;
        const float across = unit(1.0f - (float)side / (float)UI_SHADE_GLOW_FADE);
        const float down = unit(1.0f - (float)end / (float)UI_SHADE_GLOW_FADE);
        put(pixels + 4 * (size_t)i, GLOW_YELLOW, 1.0f, GLOW_ALPHA * Com_Smoothstep(unit(1.0f - Com_Diagonal(across, down))));
    }
    *rgba = pixels;
    return MOTECH_OK;
}

/**
 * Makes the round glow. Every texel is as light as it is far from the middle, so no side and no corner shows.
 * @param rgba Receives the pixels, which the caller frees.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int compose_round_glow(uint8_t **rgba) {
    constexpr int SIDE = UI_SHADE_ROUND_SIDE;
    static constexpr float HALF = 0.5f * (float)SIDE;
    uint8_t *pixels = calloc((size_t)SIDE * (size_t)SIDE, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    for (int i = 0; i < SIDE * SIDE; i++) {
        const float across = (float)(i % SIDE) + 0.5f - HALF, down = (float)(i / SIDE) + 0.5f - HALF;
        const float in = unit((1.0f - Com_Diagonal(across, down) / HALF) / (1.0f - UI_SHADE_ROUND_WHOLE));
        put(pixels + 4 * (size_t)i, GLOW_YELLOW, 1.0f, GLOW_ALPHA * Com_Smoothstep(in));
    }
    *rgba = pixels;
    return MOTECH_OK;
}

/* ---- the map of a climb --------------------------------------------------------------------------------------------------- */

/**
 * Makes the fog: clear round its middle, and from there it thickens evenly on every side.
 * @param rgba Receives the pixels, which the caller frees.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int compose_fog(uint8_t **rgba) {
    constexpr int SIDE = UI_SHADE_FOG_SIDE;
    static constexpr float HALF = 0.5f * (float)SIDE, CELLS = UI_SHADE_FOG_REACH / HALF;
    uint8_t *pixels = calloc((size_t)SIDE * (size_t)SIDE, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    for (int i = 0; i < SIDE * SIDE; i++) {
        const float out = CELLS * Com_Diagonal((float)(i % SIDE) + 0.5f - HALF, (float)(i / SIDE) + 0.5f - HALF);
        const float in = unit((out - UI_SHADE_FOG_CLEAR) / (UI_SHADE_FOG_WHOLE - UI_SHADE_FOG_CLEAR));
        put(pixels + 4 * (size_t)i, (Colour){0.0f, 0.0f, 0.0f}, 1.0f, UI_SHADE_FOG_ALPHA * Com_Smoothstep(in));
    }
    *rgba = pixels;
    return MOTECH_OK;
}

/**
 * Makes the dot. A clear texel is white too, so the filter blends no other colour into its edge.
 * @param rgba Receives the pixels, which the caller frees.
 * @return MOTECH_OK or MOTECH_ERR_NOMEM.
 */
static int compose_dot(uint8_t **rgba) {
    constexpr int SIDE = UI_SHADE_DOT_SIDE;
    static constexpr float HALF = 0.5f * (float)SIDE;
    uint8_t *pixels = calloc((size_t)SIDE * (size_t)SIDE, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    for (int i = 0; i < SIDE * SIDE; i++) {
        const float out = Com_Diagonal((float)(i % SIDE) + 0.5f - HALF, (float)(i / SIDE) + 0.5f - HALF);
        put(pixels + 4 * (size_t)i, (Colour){255.0f, 255.0f, 255.0f}, 1.0f, inside(out - (HALF - 1.0f)));
    }
    *rgba = pixels;
    return MOTECH_OK;
}

/** A square picture with a function of its own. */
typedef struct Square {
    const char *key;
    int side;
    int (*compose)(uint8_t **rgba);
} Square;

static const Square k_squares[] = {{UI_SHADE_GLOW_ROUND, UI_SHADE_ROUND_SIDE, compose_round_glow},
                                   {UI_SHADE_GLOW, UI_SHADE_GLOW_SIDE, compose_glow},
                                   {UI_SHADE_FOG, UI_SHADE_FOG_SIDE, compose_fog},
                                   {UI_SHADE_DOT, UI_SHADE_DOT_SIDE, compose_dot}};

int UI_ShadeCompose(const char *key, uint8_t **rgba, uint32_t *width, uint32_t *height) {
    for (size_t i = 0; i < sizeof k_squares / sizeof k_squares[0]; i++) {
        if (strcmp(key, k_squares[i].key) == 0) {
            *width = *height = (uint32_t)k_squares[i].side;
            return k_squares[i].compose(rgba);
        }
    }
    if (strcmp(key, UI_SHADE_PORTRAIT) == 0) {
        *width = (uint32_t)UI_SHADE_PORTRAIT_WIDE;
        *height = (uint32_t)UI_SHADE_PORTRAIT_HIGH;
        return compose_portrait(rgba);
    }
    static const struct {
        const char *key;
        const TabShape *tab;
        bool light;
    } uprights[] = {{UI_SHADE_TAB_UP, &k_up, false},
                    {UI_SHADE_TAB_DOWN, &k_down, false},
                    {UI_SHADE_TAB_LIT_UP, &k_up, true},
                    {UI_SHADE_TAB_LIT_DOWN, &k_down, true}};
    for (size_t i = 0; i < sizeof uprights / sizeof uprights[0]; i++) {
        if (strcmp(key, uprights[i].key) != 0) {
            continue;
        }
        const int columns = uprights[i].tab->columns * TAB_TEXELS;
        uint8_t *pixels = calloc((size_t)columns * (size_t)TAB_ROWS, 4);
        if (!pixels) {
            return MOTECH_ERR_NOMEM;
        }
        draw_tab(pixels, uprights[i].tab, true, uprights[i].light);
        *rgba = pixels;
        *width = (uint32_t)columns;
        *height = (uint32_t)TAB_ROWS;
        return MOTECH_OK;
    }
    static const char *const keys[] = UI_SHADE_KEYS;
    constexpr int count = sizeof keys / sizeof keys[0];
    int at = 0;
    while (at < count && strcmp(key, keys[at]) != 0) {
        at++;
    }
    if (at == count) {
        return MOTECH_ERR_NOT_FOUND;
    }
    /* The keys come in pairs, the left one first: the veils, then the tabs and the lights of either width. */
    const bool veil = at < 2, right = at % 2 != 0, light = at % 4 < 2;
    const TabShape *tab = at < 6 ? &k_tab : &k_narrow;
    const int columns = veil ? VEIL_TEXELS : tab->columns * TAB_TEXELS;
    const int rows = veil ? 1 : TAB_ROWS;
    uint8_t *pixels = calloc((size_t)columns * (size_t)rows, 4);
    if (!pixels) {
        return MOTECH_ERR_NOMEM;
    }
    if (veil) {
        draw_veil(pixels, !right);
    } else {
        draw_tab(pixels, tab, right, light);
    }
    *rgba = pixels;
    *width = (uint32_t)columns;
    *height = (uint32_t)rows;
    return MOTECH_OK;
}
