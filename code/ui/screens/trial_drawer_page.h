/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pages of the drawer over a map of the Trials: the right console of the cartridge with one plain plate of steel between its windows.
 *
 * With the match of a stage the upper window has ENTER MATCH over GO BACK, and the lower one the preview of the stage (map_preview.h). With the
 * list of a run the lower window has INVENTORY, LOADOUT and OPTIONS, and the upper one is empty glass.
 *
 * The drawer comes last on its page, so it lies over the map and the left console. It is the edge at the right pulled out: while it is on
 * the page that edge is not drawn, and the rail slides from where the edge had it. trial_drawer.h says how far it is out.
 */
#ifndef UI_SCREENS_TRIAL_DRAWER_PAGE_H
#define UI_SCREENS_TRIAL_DRAWER_PAGE_H

#include <stdbool.h>

#include "ui/mwui_menu.h"
#include "ui/screens/map_preview.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The text key of OPTIONS in the list, which the page answers. */
#define TRIAL_DRAWER_OPTIONS_KEY "trials.drawer.options"

/** The pages of the drawer: the glass of each window, the steel, its plain plate, what takes the pointer with the rows, and the outer trim
 * that stands still over them while they slide. */
enum { TRIAL_DRAWER_PAGES = 6 };

/**
 * Tells whether a row is one of those the drawer holds now.
 * @param id The row.
 * @return True for INVENTORY, LOADOUT and OPTIONS of a list, and for ENTER MATCH and GO BACK of a match.
 */
[[nodiscard]] bool TrialDrawerPage_Has(int id);

/**
 * Builds the drawer where it is now. The arena of a match has its window once the drawer stands. Until then four dots stand there.
 * @param stage The row of the chosen stage, which the list leads back to.
 * @param preview What a match shows of that stage. Its picture is the flight. A list reads none of it.
 * @param pages Receives the pages, whose nodes are valid until the next build.
 */
void TrialDrawerPage_Build(int stage, const MapPreview *preview, MwuiNode pages[TRIAL_DRAWER_PAGES]);

#ifdef __cplusplus
}
#endif

#endif
