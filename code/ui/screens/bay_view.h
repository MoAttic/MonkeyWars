/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The boxes of the menus the game draws its 3D in: the bays a fighter breathes in, the room of a turning item and the
 * square with the arena.
 *
 * A view says where a box stands in cells of the menu grid, which side of the page it keeps to, what it does with the cells the
 * bays of a wide window gain and how the page around it widens. The page takes its node from the view and the game asks
 * BayView_Box for the pixels, so the picture and the hole in the steel are the same box in every window.
 */
#ifndef UI_SCREENS_BAY_VIEW_H
#define UI_SCREENS_BAY_VIEW_H

#include <math.h>
#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The boxes of the bays at 4:3, in cells of the menu grid: the first fighter above, and below the arena or the second fighter.
 * On a wider window every one of them, except on a narrow console (PageConsoleWiden), gains the cells bay_extra.h gives, and the rack, the inner end of the steel and the glass
 * move to the right by as many. */
#define CONSOLE_BAY_FIGHTER {18, 15, 34, 79}
#define CONSOLE_BAY_ARENA {18, 128, 66, 79}
#define CONSOLE_BAY_SECOND {18, 128, 34, 79}

/** The box over a Trials map (trial_box.h): its box, which widens with the window, and the window on the arena in it, both at the top
 * of the page. trial_box.h moves them to the foot. */
#define CONSOLE_BAR {105, 3, 158, 56}
#define CONSOLE_BAR_ARENA {111, 9, 86, 43}

/** A box of a page that the game draws into, or beside which a part of the page stands. */
typedef struct BayView {
    const MwuiWiden *widen; /* how the page around it widens */
    MwuiCells cells;        /* its box at 4:3 */
    MwuiGrow grow;          /* what it does with each cell a bay gains */
    MwuiHold hold;          /* the side of the page it keeps to */
} BayView;

/** A target in units of the screen the game writes its boxes on. */
typedef struct BayScale {
    float x, y;
} BayScale;

/** A box in whole units of that screen. */
typedef struct BayUnits {
    int left, top, width, height;
} BayUnits;

/**
 * Finds the pixels of a view.
 * @param view The view.
 * @param target_w Width of the render target in pixels.
 * @param target_h Height of the render target in pixels.
 * @param out Receives the box. A refusal leaves it unchanged.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a null pointer or a target with no finite size.
 */
[[nodiscard]] int BayView_Box(const BayView *view, float target_w, float target_h, MwuiRect *out);

/**
 * Finds the view of a bay of the left console.
 * @param cells Its box.
 * @param narrow Whether the bays keep the width of the cartridge in every window.
 * @param racked Whether a rack stands beside it, so it widens with the window.
 * @return The view.
 */
[[nodiscard]] BayView BayView_Console(MwuiCells cells, bool narrow, bool racked);

/**
 * Answers where the square with the arena lies on a page.
 * @param node_id MATCH_VIEW_ARENA, TRIALS_ID_VIEW_LOWER, TRIALS_ID_VIEW_BAR or PAUSE_VIEW_NOTICE_ARENA.
 * @param narrow Whether the bays of the console keep the width of the cartridge. The bar always stands beside narrow ones.
 * @param target_w Width of the render target in pixels.
 * @param target_h Height of the render target in pixels.
 * @param out Receives the box in target pixels.
 * @behavior TRIALS_ID_VIEW_BAR is where the box of trial_box.h is aimed, which the page shows a tick later.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id that is no such square, or MOTECH_ERR_INVALID as BayView_Box.
 */
[[nodiscard]] int UI_ArenaViewportRect(int node_id, bool narrow, float target_w, float target_h, MwuiRect *out);

/**
 * Answers where the columns of the box over a Trials map lie on its page, from the top of the page to its foot.
 * @param target_w Width of the render target in pixels.
 * @param target_h Height of the render target in pixels.
 * @param out Receives the columns in target pixels.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID as BayView_Box.
 */
[[nodiscard]] int UI_TrialMapRect(float target_w, float target_h, MwuiRect *out);

/**
 * Finds how the pixels of a target become units of the reference screen of the game.
 * @param target_w Width of the target, above 0.
 * @param target_h Height of the target, above 0.
 * @param screen_w Width of the reference screen.
 * @param screen_h Height of the reference screen.
 * @return The factor of each side.
 */
static inline BayScale BayView_Scale(float target_w, float target_h, int screen_w, int screen_h) {
    return (BayScale){(float)screen_w / target_w, (float)screen_h / target_h};
}

/**
 * Finds the whole units that cover a box. A unit is several pixels wide, so a box rounded to the nearest one can end short of its hole in
 * the steel and leave a line there with nothing behind it. What this one is larger lies under the steel, which is drawn over it.
 * @param box The box in target pixels.
 * @param to The factor of each side.
 * @return The units.
 */
static inline BayUnits BayView_Cover(MwuiRect box, BayScale to) {
    static constexpr float SLACK = 1e-3f; /* an edge that is on a unit but for the last bits of a float stays there */
    const int left = (int)floorf(box.x0 * to.x + SLACK), top = (int)floorf(box.y0 * to.y + SLACK);
    return (BayUnits){.left = left,
                      .top = top,
                      .width = (int)ceilf(box.x1 * to.x - SLACK) - left,
                      .height = (int)ceilf(box.y1 * to.y - SLACK) - top};
}

#ifdef __cplusplus
}
#endif

#endif
