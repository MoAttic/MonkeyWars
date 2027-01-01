/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pictures of the wide menu pages that no archive picture holds, made at load: the veil that covers the glass and
 * the empty squares beside the portrait grid, the steel tab beside a grid that scrolls sideways, the grey tile behind the portrait of
 * a pack character, the soft glow behind the icon under the cursor or the pointer, the fog over the map of a climb and the dot its ways
 * are drawn with.
 */
#ifndef UI_SHADE_H
#define UI_SHADE_H

#include <stdint.h>

/** The image keys of the two veils, named for the side of the grid each lies on. */
#define UI_SHADE_VEIL_LEFT "shade/veil/left"
#define UI_SHADE_VEIL_RIGHT "shade/veil/right"
/** The image keys of the two tabs with the shadow behind them, and those of the light of an arrow that lies over its tab. */
#define UI_SHADE_TAB_LEFT "shade/tab/left"
#define UI_SHADE_TAB_RIGHT "shade/tab/right"
#define UI_SHADE_TAB_LIT_LEFT "shade/tab/lit/left"
#define UI_SHADE_TAB_LIT_RIGHT "shade/tab/lit/right"
/** The same four of the narrow tab, for a window with little room between the steel and the grid. */
#define UI_SHADE_TAB_NARROW_LEFT "shade/tab/narrow/left"
#define UI_SHADE_TAB_NARROW_RIGHT "shade/tab/narrow/right"
#define UI_SHADE_TAB_NARROW_LIT_LEFT "shade/tab/narrow/lit/left"
#define UI_SHADE_TAB_NARROW_LIT_RIGHT "shade/tab/narrow/lit/right"
/** The tab of the right side with its arrow up or down, for rows that scroll, and the light of each arrow. */
#define UI_SHADE_TAB_UP "shade/tab/up"
#define UI_SHADE_TAB_DOWN "shade/tab/down"
#define UI_SHADE_TAB_LIT_UP "shade/tab/lit/up"
#define UI_SHADE_TAB_LIT_DOWN "shade/tab/lit/down"
/** The image key of the grey tile a portrait with a clear background stands on. */
#define UI_SHADE_PORTRAIT "shade/portrait"
/** The image key of the soft yellow light behind an arrow, a keycap, a badge or a stage. It has no edge. The scene draws it in nine parts
 * (MwuiNode.glow), so its light fades over the same length on every side of a box of any shape. */
#define UI_SHADE_GLOW "shade/glow"
/** The image key of the same light behind a round picture: it is whole up to UI_SHADE_ROUND_WHOLE of its radius and clears evenly all
 * round from there to its edge. */
#define UI_SHADE_GLOW_ROUND "shade/glow/round"
/** The image key of the fog over a map: black that clears round its middle. */
#define UI_SHADE_FOG "shade/fog"
/** The image key of a white round dot with a soft edge, which is drawn in the colour of what it is a part of (ui_trail.h). */
#define UI_SHADE_DOT "shade/dot"
/** All the keys above, the shades an asset set holds from its creation. */
#define UI_SHADE_KEYS                                                                                                   \
    {UI_SHADE_VEIL_LEFT,        UI_SHADE_VEIL_RIGHT,        UI_SHADE_TAB_LEFT,            UI_SHADE_TAB_RIGHT,            \
     UI_SHADE_TAB_LIT_LEFT,     UI_SHADE_TAB_LIT_RIGHT,     UI_SHADE_TAB_NARROW_LEFT,     UI_SHADE_TAB_NARROW_RIGHT,     \
     UI_SHADE_TAB_NARROW_LIT_LEFT, UI_SHADE_TAB_NARROW_LIT_RIGHT, UI_SHADE_PORTRAIT,       UI_SHADE_TAB_UP,              \
     UI_SHADE_TAB_DOWN,            UI_SHADE_TAB_LIT_UP,           UI_SHADE_TAB_LIT_DOWN,   UI_SHADE_GLOW,                \
     UI_SHADE_GLOW_ROUND,          UI_SHADE_FOG,                  UI_SHADE_DOT}

/** The size of a tab in cells of the menu grid, and the width of the narrow one, which is as high. */
constexpr int UI_SHADE_TAB_WIDE = 11, UI_SHADE_TAB_HIGH = 38, UI_SHADE_TAB_NARROW = 8;
/** The cells its shadow and its light reach past it: above, under and toward the grid. The picture is larger by them. That of the
 * narrow tab ends with its steel toward the grid, where a picture of the page begins. */
constexpr int UI_SHADE_TAB_FADE = 6;

/** The size of the tile in texels, that of a portrait of the cartridge, so it is as soft on the screen as one. */
constexpr int UI_SHADE_PORTRAIT_WIDE = 27, UI_SHADE_PORTRAIT_HIGH = 30;

/** The side of the picture of the glow in texels and how many of them the light fades over at each side, and how far the glow reaches past
 * what it lies behind, in cells of the menu grid or in design units. */
constexpr int UI_SHADE_GLOW_SIDE = 34, UI_SHADE_GLOW_FADE = 16, UI_SHADE_GLOW_REACH = 3;
/** The side of the picture of the round glow in texels, and the share of its radius up to which it is whole. */
constexpr int UI_SHADE_ROUND_SIDE = 44;
static constexpr float UI_SHADE_ROUND_WHOLE = 0.58f;
/** The side of the picture of the fog in texels and how far it reaches from its middle in cells of the menu grid, past the edge of the
 * widest window. The cells up to which it is clear, those from which it is whole, and its alpha there. */
constexpr int UI_SHADE_FOG_SIDE = 256;
static constexpr float UI_SHADE_FOG_REACH = 500.0f, UI_SHADE_FOG_CLEAR = 34.0f, UI_SHADE_FOG_WHOLE = 112.0f, UI_SHADE_FOG_ALPHA = 0.93f;
/** The side of the picture of the dot in texels. Its round part ends one texel inside every edge. */
constexpr int UI_SHADE_DOT_SIDE = 16;

/**
 * Gives how far the veil covers what lies under it.
 * @param u The way from the grid, 0, to the console, 1. A value outside is held to the nearer end.
 * @return The alpha, 0 at the grid.
 */
float UI_ShadeVeilAlpha(float u);

/**
 * Makes the picture of a shade key.
 * @param key One of the keys above.
 * @param rgba Receives the pixels, 4 bytes a texel with straight alpha, which the caller frees.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for another key or MOTECH_ERR_NOMEM.
 */
int UI_ShadeCompose(const char *key, uint8_t **rgba, uint32_t *width, uint32_t *height);

#endif
