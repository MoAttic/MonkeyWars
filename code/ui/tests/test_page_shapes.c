/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_page_shapes.c
 * @brief Every way a square page of the menus widens reaches both edges of a window of 4:3, 16:9, 20:9 and 21:9, so no bar of black stands
 *        beside it, and its cells stay square in each.
 */
#include <math.h>
#include <stdio.h>

#include "../mwui_menu.h"
#include "../screens/console_page.h"
#include "../screens/select_rack.h"
#include "../screens/trial_matchup.h"
#include "test_check.h"

/** The shapes of window, each in two sizes. */
static const float k_windows[][2] = {{640, 480},   {1440, 1080}, {1280, 720},  {1920, 1080},
                                     {2400, 1080}, {3200, 1440}, {2520, 1080}, {3440, 1440}};
enum { WINDOWS = sizeof k_windows / sizeof k_windows[0] };

/** Every way a page with consoles widens. */
static const struct Way {
    const char *name;
    const MwuiWiden *widen;
} k_ways[] = {{"the match setup, the options and the notices", &k_console_widen},
              {"the maps of the Trials and the options of two fighters", &k_narrow_widen},
              {"the matchup of a Trial", &k_matchup_widen},
              {"character select and weapon select", &k_rack_page},
              {"the honors", &k_honors_widen}};
enum { WAYS = sizeof k_ways / sizeof k_ways[0] };

/** The page is the whole window: what is held to a side stands at that edge, and a box held to both covers the width. */
static void check_edges(const struct Way *way, MwuiRect window) {
    const MwuiRect page = mwui_square_box(window, way->widen, (MwuiCells){0, 0, MWUI_PAGE_COLUMNS, MWUI_PAGE_ROWS}, MWUI_HOLD_SPAN);
    const MwuiRect left = mwui_square_box(window, way->widen, (MwuiCells){0, 0, 100, 100}, MWUI_HOLD_LEFT);
    const MwuiRect right = mwui_square_box(window, way->widen, (MwuiCells){MWUI_PAGE_COLUMNS - 100, 0, 100, 100}, MWUI_HOLD_RIGHT);
    const bool whole = fabsf(page.x0) <= 1.0f && fabsf(page.x1 - window.x1) <= 1.0f && fabsf(page.y0) <= 1.0f && fabsf(page.y1 - window.y1) <= 1.0f;
    if (!whole) {
        (void)fprintf(stderr, "%s at %.0fx%.0f: the page is %.0f to %.0f\n", way->name, (double)window.x1, (double)window.y1, (double)page.x0, (double)page.x1);
    }
    Test_Check(whole, "the page fills the window");
    Test_Check(fabsf(left.x0) <= 1.0f && fabsf(right.x1 - window.x1) <= 1.0f, "and its consoles stand at the edges");
    Test_Check(fabsf((left.x1 - left.x0) - (left.y1 - left.y0)) <= 1.0f && fabsf((right.x1 - right.x0) - (right.y1 - right.y0)) <= 1.0f,
               "with square cells");
}

/** What is held to the middle of the page stands in the middle of the window. */
static void check_middle(const struct Way *way, MwuiRect window) {
    const MwuiRect middle = mwui_square_box(window, way->widen, (MwuiCells){0.5f * (float)MWUI_PAGE_COLUMNS - 20.0f, 0, 40, 40}, MWUI_HOLD_CENTRE);
    Test_Check(fabsf(middle.x0 + middle.x1 - window.x1) <= 2.0f, "the middle of the page is that of the window");
    Test_Check(fabsf((middle.x1 - middle.x0) - (middle.y1 - middle.y0)) <= 1.0f, "and nothing there stretches");
}

/**
 * Runs the checks on every way a page widens in every window.
 * @return 0 when every check passed
 */
int main(void) {
    for (int i = 0; i < WAYS * WINDOWS; i++) {
        const float *size = k_windows[i % WINDOWS];
        const MwuiRect window = {0.0f, 0.0f, size[0], size[1]};
        check_edges(&k_ways[i / WINDOWS], window);
        check_middle(&k_ways[i / WINDOWS], window);
    }
    puts("page_shapes: ok");
    return 0;
}
