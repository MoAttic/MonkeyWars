/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The boxes of the menus the game draws its 3D in. See bay_view.h.
 */
#include "ui/screens/bay_view.h"

#include <math.h>
#include <stddef.h>

#include "motech/status.h"
#include "ui/bay_extra.h"
#include "ui/screens/console_page.h"
#include "ui/screens/map_preview.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/trial_matchup.h"
#include "ui/screens/trials_screens.h"

int BayView_Box(const BayView *view, float target_w, float target_h, MwuiRect *out) {
    const bool finite = isfinite(target_w) && isfinite(target_h);
    if (!view || !out || !finite) {
        return MOTECH_ERR_INVALID;
    }
    if (!(target_w > 0.0f) || !(target_h > 0.0f)) {
        return MOTECH_ERR_INVALID;
    }
    const MwuiRect target = {0.0f, 0.0f, target_w, target_h};
    *out = mwui_square_box(target, view->widen, bay_extra_cells(target, view->widen, view->cells, view->grow), view->hold);
    return MOTECH_OK;
}

BayView BayView_Console(MwuiCells cells, bool narrow, bool racked) {
    return (BayView){.widen = PageConsoleWiden(narrow),
                     .cells = cells,
                     .grow = racked ? (MwuiGrow)PAGE_BAY_GROWS : (MwuiGrow){0},
                     .hold = MWUI_HOLD_LEFT};
}

int UI_ArenaViewportRect(int node_id, bool narrow, float target_w, float target_h, MwuiRect *out) {
    /* The match setup has no rack beside its bay, and the bays beside a map of the Trials never widen. */
    static const struct {
        int id;
        MwuiCells cells;
        bool racked;
        MwuiHold hold;
    } squares[] = {{MATCH_VIEW_ARENA, CONSOLE_BAY_ARENA, false, MWUI_HOLD_LEFT},
                   {TRIALS_ID_VIEW_LOWER, CONSOLE_BAY_ARENA, true, MWUI_HOLD_LEFT},
                   {PAUSE_VIEW_NOTICE_ARENA, CONSOLE_BAY_ARENA, true, MWUI_HOLD_LEFT},
                   {MAP_PREVIEW_VIEW, CONSOLE_BAY_PREVIEW, false, MWUI_HOLD_LEFT},
                   {MAP_PREVIEW_DRAWER_VIEW, CONSOLE_BAY_DRAWER_PREVIEW, false, MWUI_HOLD_RIGHT}};
    if (node_id == TRIALS_ID_VIEW_MATCHUP) {
        return BayView_Box(&k_matchup_arena, target_w, target_h, out);
    }
    for (size_t i = 0; i < sizeof squares / sizeof squares[0]; i++) {
        if (squares[i].id == node_id) {
            BayView view = BayView_Console(squares[i].cells, narrow, squares[i].racked);
            view.hold = squares[i].hold;
            return BayView_Box(&view, target_w, target_h, out);
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}
