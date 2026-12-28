/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mission tree of the Trials: its 36 stages, the 64 links between them and the way each is lit.
 */
#ifndef UI_SCREENS_TRIAL_TREE_H
#define UI_SCREENS_TRIAL_TREE_H

#include "ui/mwui_menu.h"
#include "ui/screens/trials_screens.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The pages of the tree: its links, its stages and the rows that take the cursor. */
enum { TRIAL_TREE_PAGES = 3 };

/** The alphas of a stage and of a link, by TrialStage. A link is as dim as the dimmer of its two stages. */
enum { TRIAL_TREE_ALPHA_SHUT = 20, TRIAL_TREE_ALPHA_PENDING = 70, TRIAL_TREE_ALPHA_FINISHED = 170 };

/**
 * Builds the tree a catalog shows. A stage that is open is a row with the id TRIALS_ID_LEVEL_FIRST plus its number, and the
 * directions of the row lead to its neighbours on the tree. The pictures of the stage carry the same id, so they light up
 * under the cursor.
 * @param catalog The stages and their neighbours.
 * @param pages Receives the pages, whose nodes are valid until the next build.
 */
void TrialTree_Build(const TrialsCatalog *catalog, MwuiNode pages[TRIAL_TREE_PAGES]);

#ifdef __cplusplus
}
#endif

#endif
