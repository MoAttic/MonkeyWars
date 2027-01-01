/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Graphic Row Selector: a row left and right turn, which shows a graphic and a caption under it between two arrows, all in
 * one box that takes the cursor and the highlight. The arrows stand in the middle of the height of that box. A press on an arrow turns it that way, and one on the graphic or the caption turns it
 * on. The headcount counts warriors with it and the mode page picks a mode.
 */
#ifndef UI_SCREENS_GRAPHIC_ROW_H
#define UI_SCREENS_GRAPHIC_ROW_H

#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The pixels of the reference window between the foot of a graphic and the box of its caption. */
#define GRAPHIC_ROW_GAP 11.0f

/** One row. */
typedef struct GraphicRow {
    int id;
    const MwuiStep *step;   /* where the directions lead from the row */
    MwuiCells box;          /* what takes the cursor and the highlight */
    MwuiCells graphic;      /* the picture between the arrows, which takes a press as the row does */
    float left, right;      /* the left edges of the two arrows */
    float arrow_w, arrow_h; /* the size of an arrow */
    bool spans;             /* the row is as wide as the glass between two consoles, so its arrows stay with the sides of a wide window.
                               Any other row stands in the middle */
} GraphicRow;

/** The nodes GraphicRow_Build writes: the box, the two arrows and the bound of the graphic. */
enum { GRAPHIC_ROW_NODES = 4 };

/**
 * Builds the box of a row, its arrows and the bound of its graphic, which draws nothing.
 * @param row The row.
 * @param out Receives the box, the left arrow, the right one and the bound.
 */
void GraphicRow_Build(const GraphicRow *row, MwuiNode out[GRAPHIC_ROW_NODES]);

/**
 * Finds the box of a caption, which starts GRAPHIC_ROW_GAP under its graphic.
 * @param graphic The box of the graphic.
 * @param x The left edge of the caption in cells.
 * @param w Its width.
 * @param h Its height.
 * @return The box of the caption.
 */
MwuiCells GraphicRow_Caption(MwuiCells graphic, float x, float w, float h);

#ifdef __cplusplus
}
#endif

#endif
