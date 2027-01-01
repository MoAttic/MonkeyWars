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

/** The bays of fighters with no rack beside them, the whole windows of the steel: the upper one for who climbs The Netherscape alone, and both
 * for the two of a Trial. */
#define CONSOLE_BAY_WIDE {18, 15, 66, 79}
#define CONSOLE_BAY_WIDE_SECOND {18, 128, 66, 79}

/** The lower window of the right console, held to the right: the mirror of the arena on the left. */
#define CONSOLE_BAY_DRAWER {200, 128, 66, 79}
/** The arena of the stage under the cursor of a map of the Trials, in the upper part of the lower window. Its words stand under it. */
#define CONSOLE_BAY_PREVIEW {18, 128, 66, 44}
/** The arena of the stage chosen on a map of two fighters, in the same part of the drawer. */
#define CONSOLE_BAY_DRAWER_PREVIEW {200, 128, 66, 44}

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
 * @param node_id MATCH_VIEW_ARENA, TRIALS_ID_VIEW_LOWER, MAP_PREVIEW_VIEW, MAP_PREVIEW_DRAWER_VIEW, TRIALS_ID_VIEW_MATCHUP or PAUSE_VIEW_NOTICE_ARENA.
 * @param narrow Whether the bays of the console keep the width of the cartridge. The one between two consoles reads it not.
 * @param target_w Width of the render target in pixels.
 * @param target_h Height of the render target in pixels.
 * @param out Receives the box in target pixels. That of MAP_PREVIEW_DRAWER_VIEW is where the window stands once the drawer is out.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id that is no such square, or MOTECH_ERR_INVALID as BayView_Box.
 */
[[nodiscard]] int UI_ArenaViewportRect(int node_id, bool narrow, float target_w, float target_h, MwuiRect *out);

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
    const float left = floorf(box.x0 * to.x + SLACK), right = ceilf(box.x1 * to.x - SLACK);
    const float top = floorf(box.y0 * to.y + SLACK), foot = ceilf(box.y1 * to.y - SLACK);
    return (BayUnits){.left = (int)left, .top = (int)top, .width = (int)(right - left), .height = (int)(foot - top)};
}

#ifdef __cplusplus
}
#endif

#endif
