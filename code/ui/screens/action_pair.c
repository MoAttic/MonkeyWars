/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The two ways off a menu. See action_pair.h.
 */
#include "ui/screens/action_pair.h"

#include "ui/screens/steel_square.h"
#include "ui/ui_text.h"

/** The width of a row, whose bar holds the longest words of the pair, and its height: the way from one row to the other, so the two
 * meet and never overlap. The boxes of their words are taller and overlap where the font has no ink. */
static constexpr float PAIR_WIDE = 117.0f, PAIR_HIGH = (STEEL_GO_BACK - STEEL_CONTINUE) / STEEL_GRID_PX;
/** The cells between the words and each end of the bar at least. */
static constexpr float PAIR_ENDS = 3.0f;

/** Builds the row and the words of one way around the middle of its line, in pixels of the reference window. */
static void build_way(const ActionWay *way, float middle, float line, MwuiNode *row, MwuiNode *words) {
    const MwuiCells cells = {middle - 0.5f * PAIR_WIDE, line / STEEL_GRID_PX - 0.5f * PAIR_HIGH, PAIR_WIDE, PAIR_HIGH};
    *row = (MwuiNode){.kind = MWUI_BUTTON, .id = way->id, .bare = 1, .bar = MWUI_BAR_CURSOR, .step = way->step, .cells = cells};
    *words = (MwuiNode){.kind = MWUI_LABEL, .id = way->id, .text_key = way->text_key, .bare = 1, .thin = 1,
                        .bank = UI_FONT_STYLE_THIN_GOLD, .align = MWUI_ALIGN_CENTRE, .letters = STEEL_WAY_LETTERS, .fits = 1,
                        .cells = {cells.x + PAIR_ENDS, line / STEEL_GRID_PX - 0.5f * STEEL_WAY_HIGH, cells.w - 2.0f * PAIR_ENDS,
                                  STEEL_WAY_HIGH}};
}

void ActionPair_Build(const ActionWay *on, const ActionWay *back, float middle, MwuiNode out[ACTION_PAIR_NODES]) {
    build_way(on, middle, STEEL_CONTINUE, &out[ACTION_ON_ROW], &out[ACTION_ON_WORDS]);
    build_way(back, middle, STEEL_GO_BACK, &out[ACTION_BACK_ROW], &out[ACTION_BACK_WORDS]);
}

void ActionPair_Alone(const ActionWay *back, float middle, MwuiNode out[ACTION_ALONE_NODES]) {
    build_way(back, middle, STEEL_GO_BACK, &out[ACTION_ALONE_ROW], &out[ACTION_ALONE_WORDS]);
}
