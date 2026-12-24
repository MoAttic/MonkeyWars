/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning models of the Create Match pages and the live view of the arena.
 */
#ifndef MENU_MENU_MODELS_H
#define MENU_MENU_MODELS_H

#include "TYPES.H"

struct MenuModelItem;

/**
 * Places the item a player turns on the loadout page, with no model yet.
 * @param item Receives the placement.
 * @param player Player slot 0 to 3.
 */
void Menu_PlaceLoadoutItem(struct MenuModelItem *item, s32 player);

/**
 * Draws the models of the page on top: the item under each choosing player's cursor on the loadout page, the four category
 * heads on the arena page, and the head of the category in the lower bay while a Gauntlet is chosen. Draws nothing on any
 * other page. Call it once a built frame, after the world.
 */
void Menu_DrawModels(void);

/**
 * Steps the live view of the arena once a built frame. It opens its scene when the arena page, the mission tree or the match
 * start notice of a trial comes up, flies through an arena once the cursor has rested on it, and releases the scene when the
 * player leaves them. On the mission tree and the options opened over it, it stands the fighters of the trial in the bays too.
 */
void Menu_StepArenaView(void);

/** Releases the scene of the arena view, before a match loads its own. Does nothing when none is open. */
void Menu_CloseArenaView(void);

#endif
