/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The covers: the sweeps to black of menu_transition.h over a change of screen. A cover is one node that draws its sweep
 *         as it stands at each render, so no step of the game builds it again.
 */
#ifndef UI_SCREENS_COVER_SCREENS_H
#define UI_SCREENS_COVER_SCREENS_H

#include "ui/menu_transition.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owners of the covers that lie on a layer of their own. The main menu shows its cover in place of its rows. */
enum {
    COVER_OWNER_MATCH = 20037,
    COVER_OWNER_RESULTS = 20038,
    COVER_OWNER_BOOT = 20039
};

/**
 * Gives the tree of a cover.
 * @param cover The cover.
 * @return The root, which nothing on it can focus.
 */
const MwuiNode *UI_CoverTree(MenuCover cover);

#ifdef __cplusplus
}
#endif

#endif
