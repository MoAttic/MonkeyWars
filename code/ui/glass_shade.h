/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pictures of the floating glass panel of character select (screens/glass_panel.h), made at load: the worn bronze line round it, the
 * sunk bar its value stands on, the yellow light of that bar under the pointer and its gold arrows, at rest and lit.
 */
#ifndef UI_GLASS_SHADE_H
#define UI_GLASS_SHADE_H

#include <stdint.h>

#include "motech/render.h"

/** The image keys of the line of the large panel and of the small one. */
#define GLASS_SHADE_LINE "glass/line"
#define GLASS_SHADE_LINE_SMALL "glass/line/small"
/** The image keys of the bar and of its light. */
#define GLASS_SHADE_BAR "glass/bar"
#define GLASS_SHADE_BAR_LIT "glass/bar/lit"
/** The texels of the picture of the bar that hold one of its round ends, and the texels of its height. */
enum { GLASS_SHADE_BAR_END = 16, GLASS_SHADE_BAR_HIGH = 76 };
/** The image keys of the arrows, and of those under the pointer with their glow. */
#define GLASS_SHADE_ARROW_LEFT "glass/arrow/left"
#define GLASS_SHADE_ARROW_RIGHT "glass/arrow/right"
#define GLASS_SHADE_ARROW_LIT_LEFT "glass/arrow/lit/left"
#define GLASS_SHADE_ARROW_LIT_RIGHT "glass/arrow/lit/right"
/** All the keys above, which an asset set holds from its creation. */
#define GLASS_SHADE_KEYS                                                                                                \
    {GLASS_SHADE_LINE,       GLASS_SHADE_LINE_SMALL,  GLASS_SHADE_BAR,            GLASS_SHADE_BAR_LIT,                  \
     GLASS_SHADE_ARROW_LEFT, GLASS_SHADE_ARROW_RIGHT, GLASS_SHADE_ARROW_LIT_LEFT, GLASS_SHADE_ARROW_LIT_RIGHT}

/** The outline of a panel in cells of the menu grid. */
typedef struct GlassShape {
    float wide, high;
    float slope; /* how far the cut of a corner runs along each side */
    float line;  /* the width of the line inside its edge */
} GlassShape;

/** The panel in the middle of the screen and the one in the bay of a fighter. */
static constexpr GlassShape GLASS_SHAPE_LARGE = {.wide = 112.0f, .high = 39.3f, .slope = 6.0f, .line = 1.25f};
static constexpr GlassShape GLASS_SHAPE_SMALL = {.wide = 66.0f, .high = 25.9f, .slope = 4.0f, .line = 1.0f};

/** The gold of an arrow and the room its glow has round it in the picture, as shares of the height of the gold. */
static constexpr float GLASS_ARROW_WIDE = 0.535f, GLASS_ARROW_ROOM = 0.28f;

/**
 * Makes one of the pictures.
 * @param key Its image key.
 * @param rock The stone of the menus, whose grain wears the line.
 * @param rgba Receives the pixels, which the caller frees.
 * @param width Receives the width.
 * @param height Receives the height.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for another key or MOTECH_ERR_NOMEM.
 */
[[nodiscard]] int GlassShade_Compose(const char *key, const MoTechImage *rock, uint8_t **rgba, uint32_t *width, uint32_t *height);

#endif
