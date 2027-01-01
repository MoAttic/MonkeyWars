/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pages of the drawer over a Trials map: the right console of the cartridge with one plain plate of steel between its windows.
 *
 * Over the mission tree the upper window says the name and the goal of the chosen stage, and the lower one shows the flight through its
 * arena. Over the map of a run the upper window has all of the stage, the flight over its name, its mode and its goal, and the lower one
 * always has the list: INVENTORY, LOADOUT and OPTIONS.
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

/** What the drawer shows. The mode and the goal may be empty. */
typedef struct TrialDrawerWords {
    const char *name, *mode, *goal;
    int room; /* the map of a run: the row of the chosen room, which the list leads back to. 0 for the mission tree, which has no list */
} TrialDrawerWords;

/** The text key of OPTIONS in the list, which the page answers. */
#define TRIAL_DRAWER_OPTIONS_KEY "trials.drawer.options"

/** The pages of the drawer: the glass of each window, the steel, its plain plate, the words, and what takes the pointer with the list. */
enum { TRIAL_DRAWER_PAGES = 6 };

/**
 * Tells whether a row is one of the list.
 * @param id The row.
 * @return True for INVENTORY, LOADOUT and OPTIONS.
 */
[[nodiscard]] bool TrialDrawerPage_Lists(int id);

/**
 * Builds the drawer where it is now. The arena has its window once the drawer stands. Until then that window is dark glass.
 * @param words What it shows. No word is kept.
 * @param pages Receives the pages, whose nodes are valid until the next build.
 */
void TrialDrawerPage_Build(const TrialDrawerWords *words, MwuiNode pages[TRIAL_DRAWER_PAGES]);

#ifdef __cplusplus
}
#endif

#endif
