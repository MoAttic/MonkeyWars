/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pages of the drawer over the map of The Netherscape: the right console of the cartridge with one plain plate of steel between its
 * windows. The lower window has the list, which is all the drawer is for: INVENTORY, LOADOUT and OPTIONS. The upper one is empty glass.
 *
 * The drawer comes last on its page, so it lies over the map, the left console and the edge at the right, which it covers whole.
 * trial_drawer.h says how far it is out.
 */
#ifndef UI_SCREENS_TRIAL_DRAWER_PAGE_H
#define UI_SCREENS_TRIAL_DRAWER_PAGE_H

#include <stdbool.h>

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The text key of OPTIONS in the list, which the page answers. */
#define TRIAL_DRAWER_OPTIONS_KEY "trials.drawer.options"

/** The pages of the drawer: the glass of each window, the steel, its plain plate, and what takes the pointer with the list. */
enum { TRIAL_DRAWER_PAGES = 5 };

/**
 * Tells whether a row is one of the list.
 * @param id The row.
 * @return True for INVENTORY, LOADOUT and OPTIONS.
 */
[[nodiscard]] bool TrialDrawerPage_Lists(int id);

/**
 * Builds the drawer where it is now.
 * @param room The row of the chosen room, which the list leads back to.
 * @param pages Receives the pages, whose nodes are valid until the next build.
 */
void TrialDrawerPage_Build(int room, MwuiNode pages[TRIAL_DRAWER_PAGES]);

#ifdef __cplusplus
}
#endif

#endif
