/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The box of a Trials map for two fighters. See trial_box.h.
 */
#include "ui/screens/trial_box.h"

#include "ui/screens/bay_view.h"

/** The row of the box at the foot of the mission tree, as far from the end of the page as the one at the top, and over the steel bar
 * of a run. */
static constexpr float FOOT_ROW = 163.0f, RUN_FOOT_ROW = 145.5f;

static const MwuiCells k_top = CONSOLE_BAR, k_arena = CONSOLE_BAR_ARENA;

static struct {
    bool run;
    TrialBoxSide aimed, shown;
} s_box;

MwuiCells TrialBox_At(TrialBoxSide side, bool run) {
    MwuiCells box = k_top;
    if (side == TRIAL_BOX_FOOT) {
        box.y = run ? RUN_FOOT_ROW : FOOT_ROW;
    }
    return box;
}

MwuiCells TrialBox_Arena(MwuiCells box) {
    return (MwuiCells){box.x + (k_arena.x - k_top.x), box.y + (k_arena.y - k_top.y), k_arena.w, k_arena.h};
}

TrialBoxSide TrialBox_SideFor(TrialBoxSide side, float row, bool run) {
    const float middle = 0.5f * (k_top.y + k_top.h + TrialBox_At(TRIAL_BOX_FOOT, run).y);
    if (row < middle - TRIAL_BOX_BAND) {
        return TRIAL_BOX_FOOT;
    }
    return row > middle + TRIAL_BOX_BAND ? TRIAL_BOX_TOP : side;
}

bool TrialBox_Row(MwuiRect map, float x, float y, float *row) {
    const bool across = x >= map.x0 && x < map.x1, down = y >= map.y0 && y < map.y1;
    if (!across || !down) {
        return false;
    }
    *row = (y - map.y0) / (map.y1 - map.y0) * (float)MWUI_PAGE_ROWS;
    return true;
}

void TrialBox_Open(bool run) {
    s_box.run = run;
}

void TrialBox_Point(float row) {
    s_box.aimed = TrialBox_SideFor(s_box.aimed, row, s_box.run);
}

MwuiCells TrialBox_Aimed(void) {
    return TrialBox_At(s_box.aimed, s_box.run);
}

MwuiCells TrialBox_Shown(void) {
    return TrialBox_At(s_box.shown, s_box.run);
}

bool TrialBox_Follow(void) {
    const bool moved = s_box.shown != s_box.aimed;
    s_box.shown = s_box.aimed;
    return moved;
}
