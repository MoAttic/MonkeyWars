/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The box, the arrows and the place of the caption of a Graphic Row Selector. See graphic_row.h.
 */
#include "ui/screens/graphic_row.h"

#include "ui/archive_art.h"
#include "ui/screens/steel_square.h"

/** The alpha of an arrow of a counter that has something to do and of one that has not, and of an arrow of a selector. */
enum { ALPHA_COUNTS = 200, ALPHA_COUNTS_NOT = 70, ALPHA_SELECTS = 100 };

/**
 * Builds one arrow, which stands in the middle of the height of the graphic.
 * @param row The row.
 * @param back Whether it is the left one.
 * @return The arrow.
 */
static MwuiNode arrow_of(const GraphicRow *row, bool back) {
    const float y = row->graphic.y + 0.5f * (row->graphic.h - row->arrow_h);
    MwuiNode arrow = {.kind = MWUI_IMAGE, .fit = MWUI_FIT_STRETCH, .alpha = ALPHA_COUNTS_NOT, .cells = {0.0f, y, row->arrow_w, row->arrow_h}};
    MwuiHold side = MWUI_HOLD_RIGHT;
    bool turns = row->adds;
    if (back) {
        arrow.text_key = UI_ART_ARROW_LEFT;
        arrow.cells.x = row->left;
        arrow.turns_back = row->id;
        side = MWUI_HOLD_LEFT;
        turns = row->takes;
    } else {
        arrow.text_key = UI_ART_ARROW_RIGHT;
        arrow.cells.x = row->right;
        arrow.turns_on = row->id;
    }
    if (row->mode == GRAPHIC_ROW_SELECT) {
        arrow.id = row->id;
        arrow.alpha = ALPHA_SELECTS;
        arrow.pane = 1;
        arrow.hold = side;
    } else if (turns) {
        arrow.id = row->id;
        arrow.alpha = ALPHA_COUNTS;
    }
    return arrow;
}

void GraphicRow_Build(const GraphicRow *row, MwuiNode out[GRAPHIC_ROW_NODES]) {
    out[0] = (MwuiNode){.kind = MWUI_CHOICE, .id = row->id, .bare = 1, .bar = MWUI_BAR_CURSOR, .step = row->step, .cells = row->box};
    out[1] = arrow_of(row, true);
    out[2] = arrow_of(row, false);
    out[3] = (MwuiNode){.kind = MWUI_VIEWPORT, .graphic_of = row->id, .cells = row->graphic};
    if (row->mode == GRAPHIC_ROW_SELECT) {
        out[0].pane = 1;
        out[0].hold = MWUI_HOLD_SPAN;
        out[3].hold = MWUI_HOLD_CENTRE;
    } else { /* a counter is accepted by a press on it, which turns nothing */
        out[0].say = MWUI_SAY_PRESS;
        out[0].picks = 1;
    }
}

MwuiCells GraphicRow_Caption(MwuiCells graphic, float x, float w, float h) {
    return (MwuiCells){x, graphic.y + graphic.h + GRAPHIC_ROW_GAP / STEEL_GRID_PX, w, h};
}
