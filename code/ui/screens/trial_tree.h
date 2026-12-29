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

/** The pages of the tree: its links, its stages, the rows that take the cursor and the marks over the stages. */
enum { TRIAL_TREE_PAGES = 4 };

/** How far from a stage of the tree or a room of the map the pointer still takes it, in design units. */
constexpr float TRIAL_SNAP = 12.0f;

/** The alphas of a stage and of a link, by TrialStage. A link is as dim as the dimmer of its two stages. */
enum { TRIAL_TREE_ALPHA_SHUT = 80, TRIAL_TREE_ALPHA_PENDING = 200, TRIAL_TREE_ALPHA_FINISHED = 230 };

/**
 * Builds the tree a catalog shows. A stage that is open is a row with the id TRIALS_ID_LEVEL_FIRST plus its number, and the
 * directions of the row lead to its neighbours on the tree. A mark with the same id shows whether it is chosen, under the pointer
 * or finished. The tree of two fighters is smaller and stands lower, under their bar.
 * @param catalog The stages and their neighbours.
 * @param pages Receives the pages, whose nodes are valid until the next build.
 */
void TrialTree_Build(const TrialsCatalog *catalog, MwuiNode pages[TRIAL_TREE_PAGES]);

#ifdef __cplusplus
}
#endif

#endif
