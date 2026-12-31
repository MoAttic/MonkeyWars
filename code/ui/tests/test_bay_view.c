/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_bay_view.c
 * @brief The square with the arena and the bay of a fighter come from one view, and the hole a page leaves for each is the box the
 *        game draws in, in every shape of window and after every resize.
 */
#include <math.h>
#include <string.h>

#include "../mwui_theme.h"
#include "../screens/bay_view.h"
#include "../screens/console_frame.h"
#include "../screens/console_page.h"
#include "../screens/match_ids.h"
#include "../screens/pause_ids.h"
#include "../screens/trials_screens.h"
#include "motech/status.h"
#include "steel_edge.h"
#include "test_check.h"

/** The shapes: 4:3, slimmer, 16:10, 16:9, 21:9, 32:9, portrait and odd ones. */
static const float k_windows[][2] = {{640, 480},   {1440, 1080}, {1280, 1024}, {1920, 1200}, {1920, 1080}, {3840, 2160},
                                     {2520, 1080}, {3440, 1440}, {3840, 1080}, {1080, 1920}, {419, 1999},  {1337, 777}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0], BOXES = 32 };

/** What each square with the arena is, told apart from the code under test. */
static const struct {
    int id;
    float x, y, w, h;
    bool racked, barred;
} k_squares[] = {{MATCH_VIEW_ARENA, 18, 128, 66, 79, false, false},
                 {TRIALS_ID_VIEW_LOWER, 18, 128, 66, 79, true, false},
                 {PAUSE_VIEW_NOTICE_ARENA, 18, 128, 66, 79, true, false},
                 {TRIALS_ID_VIEW_BAR, 111, 9, 86, 43, true, true}};
enum { SQUARES = sizeof k_squares / sizeof k_squares[0] };

/** Tells whether two boxes are the same to a part of a pixel. */
static bool same(MwuiRect a, MwuiRect b, float slack) {
    return fabsf(a.x0 - b.x0) <= slack && fabsf(a.y0 - b.y0) <= slack && fabsf(a.x1 - b.x1) <= slack && fabsf(a.y1 - b.y1) <= slack;
}

/** Works out a box of the left console by hand: square cells, a page of 16:9 at most in the middle, and up to 34 more cells for a bay. */
static MwuiRect by_hand(int square, bool narrow, float w, float h) {
    const float cell = fminf(w / 284.0f, h / 222.0f), columns = fminf(w / cell, 222.0f * 16.0f / 9.0f);
    const bool widens = k_squares[square].racked && !k_squares[square].barred && !narrow;
    const float extra = widens ? fminf(fmaxf(floorf(columns - 296.0f + 1e-3f), 0.0f), 34.0f) : 0.0f;
    const float left = 0.5f * (w - columns * cell) + k_squares[square].x * cell, top = 0.5f * (h - 222.0f * cell) + k_squares[square].y * cell;
    return (MwuiRect){left, top, left + (k_squares[square].w + extra) * cell, top + k_squares[square].h * cell};
}

/** The square of every page where it was measured on the cartridge grid, in every shape of window. */
static void check_squares(void) {
    for (int i = 0; i < SQUARES * WINDOWS * 2; i++) {
        const int square = i % SQUARES;
        const bool narrow = i >= SQUARES * WINDOWS;
        const float *window = k_windows[i / SQUARES % WINDOWS];
        MwuiRect box;
        Test_Check(UI_ArenaViewportRect(k_squares[square].id, narrow, window[0], window[1], &box) == MOTECH_OK, "every page has its square");
        Test_Check(same(box, by_hand(square, narrow, window[0], window[1]), 1.0f), "it stands where the grid has it");
    }
}

/** The columns the selector of a trial for two is read on are those of its box, over the whole height of the page. */
static void check_map(void) {
    for (int i = 0; i < WINDOWS; i++) {
        const float w = k_windows[i][0], h = k_windows[i][1], cell = fminf(w / 284.0f, h / 222.0f);
        MwuiRect map, view;
        Test_Check(UI_TrialMapRect(w, h, &map) == MOTECH_OK && UI_ArenaViewportRect(TRIALS_ID_VIEW_BAR, true, w, h, &view) == MOTECH_OK,
                   "the map has its columns");
        Test_Check(fabsf(view.x0 - map.x0 - 6.0f * cell) <= 1.0f && view.x1 < map.x1, "the window of the box is on them");
        Test_Check(fabsf(map.y1 - map.y0 - 222.0f * cell) <= 1.0f, "from the first row to the last");
    }
}

/** The hole in the page and the box of the game are one box, to the pixel. */
static void check_page_parity(void) {
    static const MwuiNode setup[] = {SIDE_WINDOW_ARENA(MATCH_VIEW_ARENA)}, parts[] = {SIDE_WINDOW_ARENA(TRIALS_ID_VIEW_LOWER)};
    static const MwuiCells fighter = CONSOLE_BAY_FIGHTER;
    for (int i = 0; i < WINDOWS * 4; i++) {
        const float w = k_windows[i % WINDOWS][0], h = k_windows[i % WINDOWS][1];
        const bool narrow = i / WINDOWS % 2 != 0, racked = i / WINDOWS / 2 != 0;
        MwuiNode bays[SIDE_WINDOW_ARENA_NODES + 1];
        MwuiBox boxes[BOXES];
        bays[0] = ConsoleFrame_Bay(TRIALS_ID_VIEW_UPPER, fighter);
        if (racked) {
            (void)ConsoleFrame_BayParts(bays, 1, parts, SIDE_WINDOW_ARENA_NODES);
        } else {
            memcpy(&bays[1], setup, sizeof setup);
        }
        const MwuiNode page = {.kind = MWUI_PAGE, .square = PageConsoleWiden(narrow), .hold = MWUI_HOLD_LEFT, MWUI_CHILDREN(bays)};
        const int count = mwui_layout(&page, mwui_theme_shared(), (MwuiRect){0.0f, 0.0f, w, h}, 1.0f, boxes, BOXES);
        Test_Check(count == SIDE_WINDOW_ARENA_NODES + 2, "the page solves");
        const BayView view = BayView_Console(fighter, narrow, true);
        MwuiRect upper = {0}, lower = {0};
        Test_Check(BayView_Box(&view, w, h, &upper) == MOTECH_OK &&
                       UI_ArenaViewportRect(racked ? TRIALS_ID_VIEW_LOWER : MATCH_VIEW_ARENA, narrow, w, h, &lower) == MOTECH_OK,
                   "both bays have a box");
        Test_Check(same(boxes[1].rect, upper, 0.0f), "the fighter breathes in the hole of the page");
        Test_Check(same(boxes[2].rect, lower, 0.0f), "and the arena lies in its own");
        const float cell = fminf(w / 284.0f, h / 222.0f);
        Test_Check(upper.x0 == lower.x0, "the two bays of a console stand on one column");
        Test_Check(!racked || fabsf((lower.x1 - upper.x1) - 32.0f * cell) <= 1.0f, "and widen by the same cells beside a rack");
    }
}

/** A box depends on the window alone: the way a window is resized leaves no trace, and a window twice as large has it twice as large. */
static void check_resize(void) {
    MwuiRect first[WINDOWS], box;
    for (int i = 0; i < WINDOWS; i++) {
        Test_Check(UI_ArenaViewportRect(TRIALS_ID_VIEW_LOWER, false, k_windows[i][0], k_windows[i][1], &first[i]) == MOTECH_OK, "a window has its square");
    }
    for (int i = WINDOWS - 1; i >= 0; i--) {
        const float w = k_windows[i][0], h = k_windows[i][1];
        Test_Check(UI_ArenaViewportRect(TRIALS_ID_VIEW_LOWER, false, w, h, &box) == MOTECH_OK && same(box, first[i], 0.0f), "it is the same on the way back");
        const MwuiRect twice = {2.0f * first[i].x0, 2.0f * first[i].y0, 2.0f * first[i].x1, 2.0f * first[i].y1};
        Test_Check(UI_ArenaViewportRect(TRIALS_ID_VIEW_LOWER, false, 2.0f * w, 2.0f * h, &box) == MOTECH_OK && same(box, twice, 1.0f),
                   "and grows with the window");
    }
}

/** The box on the reference screen of the game covers the same share of it. */
static void check_scale(void) {
    const BayScale to = BayView_Scale(1920.0f, 1080.0f, 320, 240);
    Test_Check(fabsf(1920.0f * to.x - 320.0f) < 1e-3f && fabsf(1080.0f * to.y - 240.0f) < 1e-3f, "the whole target is the whole screen");
}

/** The units of the arena reach every pixel of its hole and less than one unit past it, on every page in every shape of window. */
static void check_cover(void) {
    for (int i = 0; i < SQUARES * WINDOWS * 2; i++) {
        const float *window = k_windows[i / SQUARES % WINDOWS];
        const BayScale to = BayView_Scale(window[0], window[1], 320, 240);
        MwuiRect hole;
        Test_Check(UI_ArenaViewportRect(k_squares[i % SQUARES].id, i >= SQUARES * WINDOWS, window[0], window[1], &hole) == MOTECH_OK, "a page has its square");
        const BayUnits at = BayView_Cover(hole, to);
        const float past[] = {hole.x0 - (float)at.left / to.x, hole.y0 - (float)at.top / to.y, (float)(at.left + at.width) / to.x - hole.x1,
                              (float)(at.top + at.height) / to.y - hole.y1};
        for (int edge = 0; edge < 4; edge++) {
            Test_Check(past[edge] > -0.05f && past[edge] < 1.0f / (edge % 2 ? to.y : to.x) + 0.05f, "no line of the hole is left with nothing in it");
        }
    }
}

/** A target with no size and an id of no square are refused and write nothing. */
static void check_refusals(void) {
    static const float bad[] = {0.0f, -1.0f, NAN, INFINITY};
    const MwuiRect kept = {1.0f, 2.0f, 3.0f, 4.0f};
    MwuiRect box = kept;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        Test_Check(UI_ArenaViewportRect(MATCH_VIEW_ARENA, false, bad[i], 480.0f, &box) == MOTECH_ERR_INVALID &&
                       UI_ArenaViewportRect(MATCH_VIEW_ARENA, false, 640.0f, bad[i], &box) == MOTECH_ERR_INVALID,
                   "a target with no size is refused");
    }
    Test_Check(UI_ArenaViewportRect(TRIALS_ID_VIEW_UPPER, false, 640.0f, 480.0f, &box) == MOTECH_ERR_NOT_FOUND, "the bay of a fighter is no arena");
    Test_Check(UI_ArenaViewportRect(MATCH_VIEW_ARENA, false, 640.0f, 480.0f, nullptr) == MOTECH_ERR_INVALID &&
                   BayView_Box(nullptr, 640.0f, 480.0f, &box) == MOTECH_ERR_INVALID,
               "and so is a missing argument");
    Test_Check(same(box, kept, 0.0f), "a refusal writes nothing");
}

/** The steel and the rack are whole up to the edge of the bays of a trial and none of them lies over the 3D, with narrow bays and with bays
 * that widen, in every shape of window. */
static void check_bay_edges(void) {
    static SteelPictures pictures;
    static const MwuiCells bays[] = {CONSOLE_BAY_FIGHTER, CONSOLE_BAY_SECOND};
    steel_edge_load(&pictures);
    for (int i = 0; i < WINDOWS * 2; i++) {
        const float w = k_windows[i % WINDOWS][0], h = k_windows[i % WINDOWS][1];
        const bool narrow = i >= WINDOWS;
        MwuiNode racks[2 * CONSOLE_RACK_NODES], pages[CONSOLE_FRAME_PAGES + 1];
        const int badge[CONSOLE_FRAME_BADGES] = {0};
        const int count = ConsoleFrame_Rack(racks, ConsoleFrame_Rack(racks, 0, false, badge, 0), true, badge, 0);
        ConsoleFrame_Console(pages);
        pages[CONSOLE_FRAME_PAGES] = (MwuiNode){.kind = MWUI_PAGE, .hold = MWUI_HOLD_LEFT, .children = racks, .child_count = count};
        const MwuiNode root = {.kind = MWUI_PAGE, .square = PageConsoleWiden(narrow), MWUI_CHILDREN(pages)};
        MwuiBox boxes[2 * BOXES];
        const int solved = mwui_layout(&root, mwui_theme_shared(), (MwuiRect){0.0f, 0.0f, w, h}, 1.0f, boxes, 2 * BOXES);
        Test_Check(solved > 0, "the console solves");
        for (int lower = 0; lower < 2; lower++) {
            BayView hole = BayView_Console(bays[lower], narrow, true);
            hole.cells.h -= (float)lower; /* the last row of the lower bay lies under the steel */
            MwuiRect open;
            Test_Check(BayView_Box(&hole, w, h, &open) == MOTECH_OK, "a bay has its box");
            steel_edge_check(&pictures, boxes, solved, open, fminf(w / 284.0f, h / 222.0f));
        }
    }
}

/**
 * Runs the checks.
 * @return 0 when every check passed
 */
int main(void) {
    check_squares();
    check_map();
    check_page_parity();
    check_resize();
    check_scale();
    check_cover();
    check_refusals();
    check_bay_edges();
    return 0;
}
