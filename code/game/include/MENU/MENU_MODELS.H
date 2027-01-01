/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The turning models of the Create Match pages and the live view of the arena.
 */
#ifndef MENU_MENU_MODELS_H
#define MENU_MENU_MODELS_H

#include <stdbool.h>
#include <stdint.h>

#include "COMMON/OBJECTRECAT28.H"
#include "TYPES.H"
#include "ui/mwui_menu.h"

struct MenuModelItem;
struct Shared_PlayerSettingsRecord;

/**
 * Names the player who paused the running match. The fighter of that player turns in the upper bay of every options page over
 * the pause, and the match under it is left as it stands.
 * @param record The settings of the player, or nullptr when the pause ends.
 */
void Menu_ShowPauseFighter(const struct Shared_PlayerSettingsRecord *record);

/**
 * Places a turning model.
 * @param item Receives the placement.
 * @param model Model id, 0 for none yet.
 * @param scale Its scale on every axis.
 * @param position Where it stands before the menu camera.
 * @param angle The angle it starts from, in degrees.
 * @param turn The degrees it turns in a built frame.
 */
void Menu_PlaceModel(struct MenuModelItem *item, s32 model, f32 scale, CVector3 position, f32 angle, f32 turn);

/** Which model an item draws. A zeroed value is the model the item names. */
typedef struct MenuModelLook {
    uint32_t pack_key; /* the key of an adopted pack model, 0 for the model the item names */
    int32_t face;      /* which image of its materials a pack model shows, from 0 */
    bool attack;       /* the model is an attack of a body, which is drawn under the light of one */
} MenuModelLook;

/**
 * Draws a model in front of the page.
 * @param item The model.
 * @param page The box the camera's picture covers edge for edge, in target pixels.
 * @param w The width of the target.
 * @param h The height of the target.
 * @param look The model.
 * @param solid True for a model nothing shows through.
 * @param slides True for a model that stands in the left console of its page and moves with it.
 */
void Menu_DrawModelIn(struct MenuModelItem *item, MwuiRect page, float w, float h, MenuModelLook look, bool solid,
                      bool slides);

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
 * Steps the drawer over a map of the Trials (ui/screens/trial_drawer.h) once a tick: its slide, the glide of the map under it and what
 * both sound. The arena comes through the glass of its window once the drawer stands and the arena is loaded.
 * @param seconds Length of the tick.
 */
void Menu_StepTrialDrawer(double seconds);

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
