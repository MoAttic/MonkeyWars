/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The box, the arrows and the place of the caption of a Graphic Row Selector. See graphic_row.h.
 */
#include "ui/screens/graphic_row.h"

#include "ui/archive_art.h"
#include "ui/screens/steel_square.h"

/** The alpha of an arrow while the row has no cursor. */
enum { ARROW_ALPHA = 100 };

/**
 * Builds one arrow, which stands in the middle of the height of the graphic.
 * @param row The row.
 * @param back Whether it is the left one.
 * @return The arrow.
 */
static MwuiNode arrow_of(const GraphicRow *row, bool back) {
    const float y = row->graphic.y + 0.5f * (row->graphic.h - row->arrow_h);
    MwuiNode arrow = {.kind = MWUI_IMAGE, .id = row->id, .fit = MWUI_FIT_STRETCH, .alpha = ARROW_ALPHA, .pane = 1,
                      .hold = MWUI_HOLD_CENTRE, .cells = {0.0f, y, row->arrow_w, row->arrow_h}};
    if (back) {
        arrow.text_key = UI_ART_ARROW_LEFT;
        arrow.cells.x = row->left;
        arrow.turns_back = row->id;
    } else {
        arrow.text_key = UI_ART_ARROW_RIGHT;
        arrow.cells.x = row->right;
        arrow.turns_on = row->id;
    }
    if (row->spans) {
        arrow.hold = back ? MWUI_HOLD_LEFT : MWUI_HOLD_RIGHT;
    }
    return arrow;
}

void GraphicRow_Build(const GraphicRow *row, MwuiNode out[GRAPHIC_ROW_NODES]) {
    out[0] = (MwuiNode){.kind = MWUI_CHOICE, .id = row->id, .bare = 1, .bar = MWUI_BAR_CURSOR, .step = row->step, .pane = 1,
                        .hold = row->spans ? MWUI_HOLD_SPAN : MWUI_HOLD_CENTRE, .cells = row->box};
    out[1] = arrow_of(row, true);
    out[2] = arrow_of(row, false);
    out[3] = (MwuiNode){.kind = MWUI_VIEWPORT, .graphic_of = row->id, .hold = MWUI_HOLD_CENTRE, .cells = row->graphic};
}

MwuiCells GraphicRow_Caption(MwuiCells graphic, float x, float w, float h) {
    return (MwuiCells){x, graphic.y + graphic.h + GRAPHIC_ROW_GAP / STEEL_GRID_PX, w, h};
}
