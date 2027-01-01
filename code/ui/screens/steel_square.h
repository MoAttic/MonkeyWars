/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The page the screens that choose the players stand on: the lined rock, a steel bar across the middle and a steel
 * square on the bar with lined rock inside it. Every picture is a record of the menu archive of the cartridge. The pages place their
 * parts in the pixels of a 1920 by 1080 window, which the menu grid scales to any window.
 */
#ifndef UI_SCREENS_STEEL_SQUARE_H
#define UI_SCREENS_STEEL_SQUARE_H

#include <stdint.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The pixels of the reference window in one row of the menu grid, and its middle across. */
#define STEEL_GRID_PX (1080.0f / (float)MWUI_PAGE_ROWS)
#define STEEL_MIDDLE 960.0f
/** The pixels of the reference window in one pixel of the archive, for its words and its icons alike. */
#define STEEL_TEXEL (4.5f * 320.0f / 284.0f)
/** The half height of the box of a line, which has room for the tallest glyph box of the two fonts. */
#define STEEL_LINE 28.0f

/** Half the room for words inside the square. */
#define STEEL_WIDE_HALF 627.0f
/** The middle of the heading of a page. */
#define STEEL_HEADING 262.0f
/** The two ways off a page of the menu grid, one under the other: the one that leads on, as CONTINUE, then GO BACK. The middle of
 * the last line above them is at least STEEL_ACTIONS_CLEAR over the first. */
#define STEEL_CONTINUE 876.0f
#define STEEL_GO_BACK 930.0f
#define STEEL_ACTIONS_CLEAR 110.0f

/** How many times larger the words are than those of a page of the archive, for the room of the square: the heading, and the lines
 * under it. */
#define STEEL_HEADING_LETTERS 1.2f
#define STEEL_WORDS_LETTERS 1.3f
/** How many times larger the words of the two ways off a page are, as those of the teams on the mode page, and the cells of the box
 * they stand in. A line is no taller than its box, so the box is what sets their size. */
#define STEEL_WAY_LETTERS 1.6f
#define STEEL_WAY_HIGH 14.0f

/** The size of an arrow of the archive in its own pixels. */
enum { STEEL_ARROW_LONG = 10, STEEL_ARROW_DEEP = 4 };

/** The most nodes SteelSquare_Build writes and those SteelSlot_Build does. */
enum { STEEL_SQUARE_NODES = 17, STEEL_SLOT_NODES = 4 };

/** A kind of slot, the plate that stands for one warrior: its symbol, the part of the picture that is drawn, the texels that fit across
 * and down a slot, and the colours of the symbol and of the top and the foot of the plate. The colours are those under the scanlines,
 * which take a fourth of the light. */
typedef struct SteelSlot {
    const char *symbol;
    MwuiCells part;
    float across, down;
    uint32_t ink, light, ground;
} SteelSlot;

/** The slot of a human: lit, dimmer while something else is chosen, and dark for one whose turn has not come. */
extern const SteelSlot STEEL_SLOT_HUMAN, STEEL_SLOT_HUMAN_DIM, STEEL_SLOT_HUMAN_DARK;

/** The slot of a bot: lit, and dimmer once the bots are chosen. */
extern const SteelSlot STEEL_SLOT_BOT, STEEL_SLOT_BOT_DIM;

/**
 * Gives the cells of a box of the reference window.
 * @param x0 The left edge in pixels.
 * @param y0 The top edge.
 * @param x1 The right edge.
 * @param y1 The bottom edge.
 * @return The box on the menu grid.
 */
MwuiCells Steel_Px(float x0, float y0, float x1, float y1);

/**
 * Builds what a page wears. Every part stands from the first picture of the page to its last, while the contents come and go. On a
 * page of consoles the steel slides in as two doors, and the rock stands behind them.
 * @param out Receives the nodes, the first of the page.
 * @return How many there are.
 */
int SteelSquare_Build(MwuiNode out[STEEL_SQUARE_NODES]);

/**
 * Builds one slot: its plate, lighter toward the top, the symbol in the middle and the scanlines over both.
 * @param slot Who is in it.
 * @param cells Its box. A top on an even row lets the scanlines run on from those of the page.
 * @param out Receives the nodes.
 * @return How many there are.
 */
int SteelSlot_Build(const SteelSlot *slot, MwuiCells cells, MwuiNode out[STEEL_SLOT_NODES]);

#ifdef __cplusplus
}
#endif

#endif
