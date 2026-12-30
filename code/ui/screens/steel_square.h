/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The page the three screens that choose the players stand on: the lined rock, a steel bar across the middle and a steel
 * square on the bar with lined rock inside it. Every picture is a record of the menu archive of the cartridge. The pages place their
 * parts in the pixels of a 1920 by 1080 window, which the menu grid scales to any window.
 */
#ifndef UI_SCREENS_STEEL_SQUARE_H
#define UI_SCREENS_STEEL_SQUARE_H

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

/** Half the room for words inside the wide square. */
#define STEEL_WIDE_HALF 627.0f
/** Where the lines of the large square stand: half the room for words, the heading, a notice, the first row, the way to the next
 * row and the foot. */
#define STEEL_HALF 370.0f
#define STEEL_HEAD 256.0f
#define STEEL_NOTICE 368.0f
#define STEEL_LIST 440.0f
#define STEEL_PITCH 71.0f
#define STEEL_FOOT 905.0f
/** The two ways off a page of the menu grid, one under the other: the one that leads on, as CONTINUE, then GO BACK. The middle of
 * the last line above them is at least STEEL_ACTIONS_CLEAR over the first. */
#define STEEL_CONTINUE 876.0f
#define STEEL_GO_BACK 930.0f
#define STEEL_ACTIONS_CLEAR 110.0f

/** The size of an arrow of the archive in its own pixels. */
enum { STEEL_ARROW_LONG = 10, STEEL_ARROW_DEEP = 4 };

/** The large square holds the rows of a page. The small one stands between the four corners of Player Select. The wide one is as
 * high as the large one and as wide as the menu grid. */
typedef enum SteelSquareSize { STEEL_SQUARE_LARGE = 0, STEEL_SQUARE_SMALL, STEEL_SQUARE_WIDE } SteelSquareSize;

/** The most nodes SteelSquare_Build writes. */
enum { STEEL_SQUARE_NODES = 17 };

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
 * Gives the way from the middle of a square to its outer side.
 * @param size The square.
 * @return The pixels of the reference window.
 */
float SteelSquare_Outer(SteelSquareSize size);

/**
 * Builds what a page wears. Every part stands from the first picture of the page to its last, while the contents come and go. On a
 * page of consoles the steel slides in as two doors, and the rock stands behind them.
 * @param size The square.
 * @param out Receives the nodes, the first of the page.
 * @return How many there are.
 */
int SteelSquare_Build(SteelSquareSize size, MwuiNode out[STEEL_SQUARE_NODES]);

#ifdef __cplusplus
}
#endif

#endif
