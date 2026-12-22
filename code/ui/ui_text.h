/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef UI_TEXT_H
#define UI_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "motech/render.h"
#include "motech/status.h"

/**
 * @module Menu text over a PNG font atlas with proportional glyph widths.
 *
 * The atlas is images/ui/font.png: a grid of 16 columns and 6 rows that holds the characters 32 to 127 row by row,
 * every cell the same size, not necessarily square. data/ui_font_widths.bin holds one byte per character: the inked columns of the glyph, which
 * sits left aligned in its cell. A line is laid out by the sum of the glyph advances. A character outside 32 to 127 is
 * an error, never a blank cell.
 */

/** The columns of the atlas grid. */
constexpr unsigned UI_FONT_COLUMNS = 16;
/** The rows of the atlas grid. */
constexpr unsigned UI_FONT_ROWS = 6;
/** The first character of the atlas. */
constexpr unsigned UI_FONT_FIRST = 32;
/** The characters of the atlas, which is the byte count of the widths table. */
constexpr unsigned UI_FONT_COUNT = 96;
/** The gap after every glyph, in atlas pixels. */
constexpr float UI_FONT_TRACKING = 2.0f;
/** The advance of a space, in atlas pixels. */
constexpr float UI_FONT_SPACE = 11.0f;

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
 * @behavior Knows the cell size of the grid and the inked width of every glyph.
 * @invariant The atlas outlives the font and its size is a whole number of cells. No width exceeds the cell width.
 */
typedef struct UI_Font {
    const MoTechImage *atlas;
    uint32_t cell_w;
    uint32_t cell_h;
    uint8_t widths[UI_FONT_COUNT];
    float tracking; /**< the gap after every glyph, in atlas pixels */
    float space;    /**< the advance of a space, in atlas pixels */
} UI_Font;

/** The gap after every glyph of the menu font, whose atlas is cropped to its ink, in atlas pixels. */
constexpr float UI_MENU_FONT_TRACKING = 1.0f;
/** The advance of a space of the menu font, in atlas pixels. */
constexpr float UI_MENU_FONT_SPACE = 5.0f;

/**
 * The share of the box height a glyph cell takes. The menu font is cropped to its ink, so its capital fills the cell and
 * reads at about this share of a menu row.
 */
constexpr float UI_TEXT_CAPITAL = 0.70f;

/**
 * Binds a font to an atlas and its glyph widths.
 * @behavior Computes the cell size from the atlas size and copies the widths.
 * @invariant Returns MOTECH_ERR_FORMAT for an atlas that is not a whole number of cells or a width above the cell width.
 */
int UI_FontInit(UI_Font *font, const MoTechImage *atlas, const uint8_t widths[UI_FONT_COUNT]);

/**
 * Sets the spacing of a bound font.
 * @behavior Replaces the tracking and the space advance, which UI_FontInit sets to UI_FONT_TRACKING and UI_FONT_SPACE.
 * @invariant Returns MOTECH_ERR_INVALID for a missing font, a negative tracking or a space that is not above zero.
 */
int UI_FontSetSpacing(UI_Font *font, float tracking, float space);

/**
 * The width of a line.
 * @behavior Sums the glyph advances of the line, (width + UI_FONT_TRACKING) with optical pair kerning
 *           (A before T 0.8, L before T 0.7), a space is UI_FONT_SPACE, and scales the sum from atlas pixels to a glyph
 *           of glyph_h target pixels. Trimmed glyph widths already encode narrow and wide characters.
 * @invariant Returns a negative value for a missing font, a glyph height that is not above zero, or a character outside
 *            the atlas. An empty line is 0.
 */
float UI_TextMeasure(const UI_Font *font, const char *line, float glyph_h);

/**
 * Where a line lands.
 * @behavior Fills the left edge, the scale of target pixels per atlas pixel, the glyph height and the top the line is
 *           drawn with. A line wider than the box shrinks uniformly, so the glyph keeps its aspect. Left and top are whole
 *           target pixels.
 * @invariant Returns MOTECH_ERR_INVALID for an empty box, an empty line or a font with no cells, and MOTECH_ERR_FORMAT for
 *            a character outside the atlas.
 */
int UI_TextLayout(const UI_Font *font, const char *line, UI_TextBox box, UI_TextAlign align, float *left, float *scale,
                  float *glyph_h, float *top);

/**
 * Draws a line.
 * @behavior Emits one draw_quad per inked character through the renderer table, tinted by the color, each at a whole
 *           target pixel.
 * @invariant Returns MOTECH_ERR_FORMAT for a character outside the atlas. Nothing is drawn for such a line.
 */
int UI_TextEmit(const UI_Font *font, const MoTechRendererApi *renderer, const char *line, UI_TextBox box,
                UI_TextAlign align, MoTechColor color);

#endif
