/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning models of the Create Match pages and the live view of the arena.
 */
#ifndef MENU_MENU_MODELS_H
#define MENU_MENU_MODELS_H

#include "TYPES.H"

struct MenuModelItem;
struct Shared_PlayerSettingsRecord;

/**
 * Names the player who paused the running match. The fighter of that player turns in the upper bay of every options page over
 * the pause, and the match under it is left as it stands.
 * @param record The settings of the player, or nullptr when the pause ends.
 */
void Menu_ShowPauseFighter(const struct Shared_PlayerSettingsRecord *record);

/**
 * Places the item a player turns on the loadout page, with no model yet.
 * @param item Receives the placement.
 * @param player Player slot below UI_SELECT_PLAYERS.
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

/**
 * Tells whether the arena page shows the entry its cursor stands on: the head of a Gauntlet, the plan of a pack arena, or an
 * arena in flight.
 * @return True once its picture stands in the lower bay.
 */
bool Menu_ArenaShown(void);

/** Waits for the plan a worker draws and lets it go. Call it before the packs are mounted again and at the end. */
void Menu_DropPlan(void);

/** Releases the scene of the arena view, before a match loads its own. Does nothing when none is open. */
void Menu_CloseArenaView(void);

#endif
