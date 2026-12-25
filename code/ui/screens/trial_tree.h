/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mission tree of the Trials: its 36 stages, the 64 links between them and the way each is lit.
 */
#ifndef UI_SCREENS_TRIAL_TREE_H
#define UI_SCREENS_TRIAL_TREE_H

#include <stdint.h>

#include "ui/mwui_menu.h"
#include "ui/screens/trials_screens.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The pages of the tree: its links, its stages and the rows that take the cursor. */
enum { TRIAL_TREE_PAGES = 3 };

/** The alphas of a stage and of a link, by TrialStage. A link is as dim as the dimmer of its two stages. */
enum { TRIAL_TREE_ALPHA_SHUT = 20, TRIAL_TREE_ALPHA_PENDING = 70, TRIAL_TREE_ALPHA_FINISHED = 170 };

/** One picture of a stage or of a link: the archive record and its box in cells of the menu grid. */
typedef struct TrialTreePiece {
    uint8_t art;
    int16_t x, y, w, h;
} TrialTreePiece;

/** A stage: the box that takes the cursor and its pictures. A stage with no picture is none of the map. */
typedef struct TrialTreeStage {
    MwuiCells box;
    int16_t first, count;
} TrialTreeStage;

/** A link: the two stages it joins and its pictures. */
typedef struct TrialTreeLink {
    uint8_t from, to;
    int16_t first, count;
} TrialTreeLink;

/** The pictures of a map: the mission tree, or a page of a Trials run. */
typedef struct TrialTreeShape {
    const TrialTreePiece *piece;
    const TrialTreeStage *stage;
    const TrialTreeLink *link;
    int pieces, stages, links; /* stages at most TRIALS_STAGES_MOST */
} TrialTreeShape;

struct TrialsPage;

/**
 * Lays out a page of a Trials run. The stage of a room is the cell it stands on. Columns stand 24 cells apart from 110, floors
 * 26 cells apart from 178 up, and the top floor at 42, where a boss has room for its picture of 21 by 31 cells. A boss on any
 * other floor is the face alone, 16 by 23 cells.
 * @param page The page.
 * @param out Receives the shape, whose pictures are valid until the next call.
 */
void TrialTree_OfPage(const struct TrialsPage *page, TrialTreeShape *out);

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
