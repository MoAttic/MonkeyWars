/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The two ways off a menu, one under the other: the one that leads on, as CONTINUE, then GO BACK. Every page that offers both
 * builds them here, so they stand at one height, one gap apart and clear of what is above them. A page that has no way on yet builds
 * the way back alone, at the same place.
 */
#ifndef UI_SCREENS_ACTION_PAIR_H
#define UI_SCREENS_ACTION_PAIR_H

#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** One of the two. */
typedef struct ActionWay {
    int id;
    const char *text_key;
    const MwuiStep *step; /* where its directions lead, nullptr for the nearest row */
} ActionWay;

/** The nodes of the pair on a page of the menu grid: a row and its words for each way. The chosen row has the highlight of every row of a
 * menu, and its gold words pulse over it. */
enum { ACTION_ON_ROW, ACTION_ON_WORDS, ACTION_BACK_ROW, ACTION_BACK_WORDS, ACTION_PAIR_NODES };

/** The nodes of the way back alone: its row and its words. */
enum { ACTION_ALONE_ROW, ACTION_ALONE_WORDS, ACTION_ALONE_NODES };

/** The nodes of the pair in a menu of stacked rows: the clear space, then a row for each way. */
enum { ACTION_STACK_SPACE, ACTION_STACK_ON, ACTION_STACK_BACK, ACTION_STACK_NODES };

/**
 * Builds the pair at the foot of a page of the menu grid.
 * @param on The way that leads on.
 * @param back The way back.
 * @param middle The column of cells the pair stands in the middle of.
 * @param out Receives the nodes, by the places above.
 */
void ActionPair_Build(const ActionWay *on, const ActionWay *back, float middle, MwuiNode out[ACTION_PAIR_NODES]);

/**
 * Builds the way back alone, where it stands in the pair.
 * @param back The way back.
 * @param middle The column of cells it stands in the middle of.
 * @param out Receives the nodes, by the places above.
 */
void ActionPair_Alone(const ActionWay *back, float middle, MwuiNode out[ACTION_ALONE_NODES]);

/**
 * Builds the pair as the last rows of a menu of stacked rows.
 * @param on The way that leads on.
 * @param back The way back.
 * @param out Receives the nodes, by the places above.
 */
void ActionPair_Stack(const ActionWay *on, const ActionWay *back, MwuiNode out[ACTION_STACK_NODES]);

#ifdef __cplusplus
}
#endif

#endif
