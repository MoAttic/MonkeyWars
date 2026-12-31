/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The box over the map of a trial for two: its two places, the band it stays still in and the way it follows the game. */
#include "ui/screens/trial_box.h"

#include <math.h>
#include <stdlib.h>

#include "test_check.h"
#include "ui/screens/bay_view.h"

/** Tells whether a row of cells is under a box. */
static bool under(MwuiCells box, float row) {
    return row >= box.y && row < box.y + box.h;
}

/** The box and its window keep one size at both ends of the map, and the one of a run ends over the bar of its buttons. */
static void check_places(void) {
    static const MwuiCells bar = CONSOLE_BAR, arena = CONSOLE_BAR_ARENA;
    for (int run = 0; run < 2; run++) {
        for (int side = TRIAL_BOX_TOP; side <= TRIAL_BOX_FOOT; side++) {
            const MwuiCells box = TrialBox_At((TrialBoxSide)side, run != 0), view = TrialBox_Arena(box);
            Test_Check(box.x == bar.x && box.w == bar.w && box.h == bar.h, "the box keeps its size and its columns");
            Test_Check(view.w == arena.w && view.h == arena.h, "its window is 86 by 43 at both ends");
            Test_Check(view.x - box.x == arena.x - bar.x && view.y - box.y == arena.y - bar.y, "and stands at one place in it");
            Test_Check(box.y >= 0.0f && box.y + box.h <= (float)MWUI_PAGE_ROWS, "the box is on the page");
        }
    }
    const MwuiCells top = TrialBox_At(TRIAL_BOX_TOP, false), foot = TrialBox_At(TRIAL_BOX_FOOT, false);
    Test_Check(top.y == (float)MWUI_PAGE_ROWS - (foot.y + foot.h), "both ends of the tree leave the same room");
    const MwuiCells run = TrialBox_At(TRIAL_BOX_FOOT, true);
    Test_Check(run.y + run.h <= 202.5f, "the box of a run ends over the buttons");
}

/** The lower half puts the box at the top and the upper half puts it at the foot. */
static void check_halves(void) {
    for (int run = 0; run < 2; run++) {
        for (int side = TRIAL_BOX_TOP; side <= TRIAL_BOX_FOOT; side++) {
            Test_Check(TrialBox_SideFor((TrialBoxSide)side, 0.0f, run != 0) == TRIAL_BOX_FOOT, "the first row puts it at the foot");
            Test_Check(TrialBox_SideFor((TrialBoxSide)side, 221.0f, run != 0) == TRIAL_BOX_TOP, "the last row puts it at the top");
        }
    }
}

/** No row of the page leaves the selector under the box, and one that moved the box never moves it again. */
static void check_every_row(void) {
    for (int i = 0; i < 2 * 2 * 4 * MWUI_PAGE_ROWS; i++) {
        const bool run = i % 2 != 0;
        const TrialBoxSide side = i / 2 % 2 != 0 ? TRIAL_BOX_FOOT : TRIAL_BOX_TOP;
        const int quarter = i / 4;
        const float row = (float)quarter * 0.25f;
        const TrialBoxSide next = TrialBox_SideFor(side, row, run);
        Test_Check(!under(TrialBox_At(next, run), row), "the selector is never under the box");
        Test_Check(TrialBox_SideFor(next, row, run) == next, "a selector at rest moves the box once at most");
    }
}

/** Counts how often the box moves while the selector goes from one row to another. */
static int moves(TrialBoxSide *side, float from, float to, bool run) {
    int count = 0;
    for (int i = 0; i <= 400; i++) {
        const TrialBoxSide next = TrialBox_SideFor(*side, from + (to - from) * (float)i / 400.0f, run);
        count += next != *side;
        *side = next;
    }
    return count;
}

/** A hand that shakes around the middle moves nothing, and a way across the map moves the box once and before it is reached. */
static void check_band(void) {
    for (int run = 0; run < 2; run++) {
        const MwuiCells top = TrialBox_At(TRIAL_BOX_TOP, run != 0), foot = TrialBox_At(TRIAL_BOX_FOOT, run != 0);
        const float middle = 0.5f * (top.y + top.h + foot.y);
        for (int from = TRIAL_BOX_TOP; from <= TRIAL_BOX_FOOT; from++) {
            TrialBoxSide side = (TrialBoxSide)from;
            int moved = 0;
            for (int i = 0; i < 1000; i++) {
                const float off = (float)(i * 7919 % 32) - TRIAL_BOX_BAND; /* rows all over the band, each far from the one before */
                const TrialBoxSide next = TrialBox_SideFor(side, middle + off, run != 0);
                moved += next != side;
                side = next;
            }
            Test_Check(moved == 0 && side == (TrialBoxSide)from, "the box stands still in the band");
        }
        TrialBoxSide side = TRIAL_BOX_TOP;
        Test_Check(moves(&side, 220.0f, top.y + top.h, run != 0) == 1 && side == TRIAL_BOX_FOOT,
                   "the way up to the box moves it once, before it is reached");
        Test_Check(moves(&side, 0.0f, foot.y, run != 0) == 1 && side == TRIAL_BOX_TOP, "and so does the way down");
        Test_Check(moves(&side, foot.y, middle, run != 0) == 0, "the way back to the middle moves nothing");
        Test_Check(foot.y - (middle + TRIAL_BOX_BAND) >= 12.0f && middle - TRIAL_BOX_BAND - (top.y + top.h) >= 12.0f,
                   "the box leaves while the selector is a row of stages away");
    }
}

/** A point beside the map gives no row. */
static void check_rows(void) {
    const MwuiRect map = {400.0f, 100.0f, 900.0f, 1210.0f};
    float row = -1.0f;
    static const float beside[][2] = {{399.0f, 600.0f}, {900.0f, 600.0f}, {500.0f, 99.0f}, {500.0f, 1210.0f}, {-1.0e9f, -1.0e9f}, {NAN, 600.0f}};
    for (size_t i = 0; i < sizeof beside / sizeof beside[0]; i++) {
        Test_Check(!TrialBox_Row(map, beside[i][0], beside[i][1], &row) && row == -1.0f, "a point beside the map leaves the row");
    }
    Test_Check(TrialBox_Row(map, 400.0f, 655.0f, &row) && fabsf(row - 111.0f) < 0.01f, "the middle of the map is row 111");
}

/** The page shows the box where it was until it follows, so the picture of the arena is there first. */
static void check_follow(void) {
    TrialBox_Open(false);
    const float top = TrialBox_At(TRIAL_BOX_TOP, false).y, foot = TrialBox_At(TRIAL_BOX_FOOT, false).y;
    Test_Check(TrialBox_Aimed().y == top && TrialBox_Shown().y == top && !TrialBox_Follow(), "the box starts at the top");
    TrialBox_Point(40.0f);
    Test_Check(TrialBox_Aimed().y == foot && TrialBox_Shown().y == top, "it is aimed before it moves");
    Test_Check(TrialBox_Follow() && TrialBox_Shown().y == foot, "the page follows");
    TrialBox_Point(40.0f);
    Test_Check(!TrialBox_Follow(), "once");
    TrialBox_Open(true);
    Test_Check(TrialBox_Shown().y == TrialBox_At(TRIAL_BOX_FOOT, true).y, "a run has a foot of its own");
}

int main(void) {
    check_places();
    check_halves();
    check_every_row();
    check_band();
    check_rows();
    check_follow();
    return EXIT_SUCCESS;
}
