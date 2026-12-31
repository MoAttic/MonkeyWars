/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pages of the drawer over a Trials map: the right console of the cartridge with the name, the mode and the goal of the
 * chosen stage in its upper window and the flight through its arena in the lower one.
 *
 * The drawer comes last on its page, so it lies over the map, the left console and the bar at the right edge. trial_drawer.h says how
 * far it is out.
 */
#ifndef UI_SCREENS_TRIAL_DRAWER_PAGE_H
#define UI_SCREENS_TRIAL_DRAWER_PAGE_H

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The words of the drawer. The mode and the goal may be empty. */
typedef struct TrialDrawerWords {
    const char *name, *mode, *goal;
} TrialDrawerWords;

/** The pages of the drawer: the glass of each window, the steel, its strap, the words and what takes the pointer. */
enum { TRIAL_DRAWER_PAGES = 6 };

/**
 * Builds the drawer where it is now. The arena has its window once the drawer stands. Until then the lower window is dark glass.
 * @param words What it says. No word is kept.
 * @param pages Receives the pages, whose nodes are valid until the next build.
 */
void TrialDrawerPage_Build(const TrialDrawerWords *words, MwuiNode pages[TRIAL_DRAWER_PAGES]);

#ifdef __cplusplus
}
#endif

#endif
