/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_TEXT_H
#define UI_TEXT_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/render.h"
#include "motech/status.h"

/**
 * @module Menu text over a PNG font atlas.
 *
 * The atlas is images/ui/font.png: a grid of 16 columns and 6 rows that holds the characters 32 to 127 row by row,
 * every cell the same size. A line is laid out one cell per character. A character outside 32 to 127 is an error, never
 * a blank cell.
 */

/** The columns of the atlas grid. */
constexpr unsigned UI_FONT_COLUMNS = 16;
/** The rows of the atlas grid. */
constexpr unsigned UI_FONT_ROWS = 6;
/** The first character of the atlas. */
constexpr unsigned UI_FONT_FIRST = 32;

/**
 * A box a line is laid out in.
 * @behavior Holds the left, top, right and bottom edge in target pixels.
 * @invariant A usable box has x1 above x0 and y1 above y0.
 */
typedef struct UI_TextBox {
    float x0, y0, x1, y1;
} UI_TextBox;

/** Where a line sits across its box. */
typedef enum UI_TextAlign { UI_TEXT_LEFT = 0, UI_TEXT_CENTRE, UI_TEXT_RIGHT } UI_TextAlign;

/**
 * A font over a borrowed atlas image.
 * @behavior Knows the cell size of the grid.
 * @invariant The atlas outlives the font and its size is a whole number of cells.
 */
typedef struct UI_Font {
    const MoTechImage *atlas;
    uint32_t cell_w;
    uint32_t cell_h;
} UI_Font;

/** The share of the box height a capital takes. */
constexpr float UI_TEXT_CAPITAL = 0.70f;

/**
 * Binds a font to an atlas.
 * @behavior Computes the cell size from the atlas size.
 * @invariant Returns MOTECH_ERR_FORMAT for an atlas that is not a whole number of cells.
 */
int UI_FontInit(UI_Font *font, const MoTechImage *atlas);

/**
 * Where a line lands.
 * @behavior Fills the left edge, the glyph size and the column pitch the line is drawn with. A line wider than the box is
 *           squeezed across and keeps its height.
 * @invariant Returns MOTECH_ERR_INVALID for an empty box, an empty line or a font with no cells.
 */
int UI_TextLayout(const UI_Font *font, size_t length, UI_TextBox box, UI_TextAlign align, float *left, float *glyph_w,
                  float *glyph_h, float *top);

/**
 * Draws a line.
 * @behavior Emits one draw_quad per character through the renderer table, tinted by the color.
 * @invariant Returns MOTECH_ERR_FORMAT for a character outside the atlas. Nothing is drawn for such a line.
 */
int UI_TextEmit(const UI_Font *font, const MoTechRendererApi *renderer, const char *line, UI_TextBox box,
                UI_TextAlign align, MoTechColor color);

#endif
