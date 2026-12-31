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

/** The size of the tree of two fighters, for 1 of that of one. */
constexpr float TRIAL_TREE_PAIR_SIZE = 0.815f;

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
