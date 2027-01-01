/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Graphic Row Selector: a row left and right turn, which shows a graphic between two arrows and a caption under it, all in
 * one box that takes the cursor and the highlight. A press on an arrow turns it. One on the graphic or the caption accepts a counter and
 * turns a selector on. The headcount counts warriors with it and the mode page picks a mode.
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

/** What a turn of the row does. A counter adds and takes away, so an arrow with nothing more to do is dark and takes no press. A
 * selector picks one of a ring on the glass between the consoles, so both arrows always lead on and stay with the sides of a wide
 * window. */
typedef enum GraphicRowMode { GRAPHIC_ROW_COUNTER, GRAPHIC_ROW_SELECT } GraphicRowMode;

/** One row. */
typedef struct GraphicRow {
    GraphicRowMode mode;
    int id;
    const MwuiStep *step;   /* where the directions lead from the row */
    MwuiCells box;          /* what takes the cursor and the highlight */
    MwuiCells graphic;      /* what the arrows stand beside, which takes a press as the row does */
    float left, right;      /* the left edges of the two arrows */
    float arrow_w, arrow_h; /* the size of an arrow */
    bool takes, adds;       /* a counter alone: whether the left and the right arrow have something to do */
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
