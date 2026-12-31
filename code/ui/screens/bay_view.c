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
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/trial_box.h"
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
    /* The match setup has no rack beside its bay, and the box over a Trials map always stands beside narrow bays. */
    const struct {
        int id;
        MwuiCells cells;
        bool racked, barred;
    } squares[] = {{MATCH_VIEW_ARENA, CONSOLE_BAY_ARENA, false, false},
                   {TRIALS_ID_VIEW_LOWER, CONSOLE_BAY_ARENA, true, false},
                   {PAUSE_VIEW_NOTICE_ARENA, CONSOLE_BAY_ARENA, true, false},
                   {TRIALS_ID_VIEW_BAR, TrialBox_Arena(TrialBox_Aimed()), true, true}};
    for (size_t i = 0; i < sizeof squares / sizeof squares[0]; i++) {
        if (squares[i].id == node_id) {
            const BayView view = BayView_Console(squares[i].cells, narrow || squares[i].barred, squares[i].racked);
            return BayView_Box(&view, target_w, target_h, out);
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

int UI_TrialMapRect(float target_w, float target_h, MwuiRect *out) {
    static const MwuiCells box = CONSOLE_BAR;
    BayView map = BayView_Console((MwuiCells){box.x, 0.0f, box.w, (float)MWUI_PAGE_ROWS}, true, false);
    map.hold = MWUI_HOLD_SPAN; /* the box widens with the window */
    return BayView_Box(&map, target_w, target_h, out);
}
