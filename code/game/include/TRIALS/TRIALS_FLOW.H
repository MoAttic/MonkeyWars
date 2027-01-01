/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The way through a Trials run: from character select to the map, from a room over the weapon chooser and the items to its match,
 * and from the results back to the map or, at the end, to the list. The flow alone changes the phase of the run and writes the
 * saves of the players, so every step that a crash could lose is on disk when it is done.
 */
#ifndef TRIALS_TRIALS_FLOW_H
#define TRIALS_TRIALS_FLOW_H

#include <stdbool.h>
#include <stddef.h>

#include "TYPES.H"
#include "assets/pack_additive.h"
#include "motech/fs.h"
#include "trials/player_save.h"
#include "trials/trials_campaign.h"
#include "trials/trials_run.h"
#include "ui/mwui_input.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"

struct Shared_PlayerSettingsRecord;

/**
 * Reads the Trials of the packs and says where the saves are. The boot calls it once, after the packs are mounted.
 * @param folder The folder of the saves, <user>/saves.
 * @param fs The file seam, which outlives the game.
 * @return MOTECH_OK or the refusal of the maps.
 */
int TrialsFlow_Boot(const char *folder, const MoTechFs *fs);

/** Lets go of the maps and the saves. */
void TrialsFlow_Shutdown(void);

/** The run in play, or nullptr. */
TrialsRun *TrialsFlow_Run(void);

/**
 * Finds the settings of a player of the run.
 * @param seat The seat of the run, 0 or 1.
 * @return The settings record.
 */
struct Shared_PlayerSettingsRecord *TrialsFlow_Seat(int seat);

/** Tells whether the first player has a run to go on with on the map of a Trial. */
bool TrialsFlow_HasRun(const TrialsCampaign *campaign);

/**
 * Opens the first page of a new run of the chosen Trial: the intro of The Netherscape, or character select on any other map.
 * @return MOTECH_OK or the refusal of the page.
 */
int TrialsFlow_NewRun(void);

/**
 * Opens the first page of a player on a Trial with a map: the choice to go on with the kept run, or a new run with none.
 * @return MOTECH_OK or the refusal of the page.
 */
int TrialsFlow_Enter(void);

/**
 * Starts a run on the map of the chosen Trial with the players that character select seated. It takes the place of the one before.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a map that is gone or the refusal of the map.
 */
int TrialsFlow_Begin(void);

/**
 * Goes on with the run of the chosen Trial: seats its fighters and opens the map.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for no run or for a fighter whose pack is gone, or the refusal of the run or the page.
 */
int TrialsFlow_Resume(void);

/**
 * Gives the first g_allyBotSplit bots on the side of the people a view of their own and takes it from the others: the bot
 * chosen for Player 2 first, then the ally of a run, then the bots on the team of a person in the order they join. The match
 * start calls it once every fighter has a seat and a team, before it counts the views. People, opponents and a match of bots
 * alone keep what they have, and so does a network match, where a locked seat may hold a person of another machine.
 */
void TrialsFlow_ViewPartners(void);

/** Follows a change of g_allyBotSplit in the match in play: its ally bots gain and lose their views at once. */
void TrialsFlow_FollowViews(void);

/** Fills the map page from the run. @return MOTECH_OK or MOTECH_ERR_NOT_FOUND with no run. */
int TrialsFlow_Catalog(TrialsCatalog *catalog);

/** The name in the drawer over the map: the arena or the boss of the room under the cursor. */
const char *TrialsFlow_Name(void);

/** The room under the cursor, which is the one in play during a match, or nullptr with no run. */
const TrialsRoom *TrialsFlow_Room(void);

/** The short words in the drawer over the map: what the room under the cursor plays, empty with no run. */
const char *TrialsFlow_Mode(void);

/** The long words over a match: what the room in play plays, empty with no run. */
const char *TrialsFlow_ModeTitle(void);

/**
 * Writes the goal of the room under the cursor as its match start shows it.
 * @param goal Receives the line, empty for a room with a boss, which ends when he is down, and with no run.
 * @param size The bytes of the line.
 */
void TrialsFlow_Goal(char *goal, size_t size);

/** The arena of the room under the cursor, -1 with no run. */
int TrialsFlow_Level(void);

/**
 * Tells which pack themes the floor of the room under the cursor, which is the one in play during a match. Whoever dresses a floor asks
 * this alone.
 * @return The id of the pack, empty for the cartridge and with no run.
 */
const char *TrialsFlow_Theme(void);

/**
 * Answers the map of a run. The cursor moves to a room, and a step up past the last one or the wheel peeks. A tap on a room leads to its
 * matchup, or with two fighters to the drawer, which asks about its match. The weapon chooser and the items open from their own buttons alone.
 * @param action The action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the map does not own, or a refusal.
 */
int TrialsFlow_MapAction(const MwuiAction *action);

/**
 * Keeps the run and starts the match of the room under the cursor from the map, as ENTER MATCH in the drawer of two fighters does.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND with no room under the cursor, or the refusal of the start.
 */
int TrialsFlow_StartRoom(void);

/**
 * Reads the pictures of the guns a player of the run carries into the next match. The record of the seat is armed only as that
 * match starts, so every page before it reads the run.
 * @param player The player.
 * @param badges Receives the pictures.
 * @param most The most pictures it takes.
 * @return How many were written, 0 for a player who sits outside the run.
 */
int TrialsFlow_Loadout(s32 player, int *badges, int most);

/** Tells whether a player may carry a weapon in the chooser. Outside a run every weapon goes. */
bool TrialsFlow_WeaponOpen(s32 player, s32 weapon);

/** Tells whether the chooser shows the weapons of a player from the top slot down with no gap, as it does in The Netherscape. */
bool TrialsFlow_RackPacked(s32 player);

/**
 * Shows in the chooser what a player carries.
 * @param values Receives the entry of each column, -1 for an empty one and for every one outside a run.
 */
void TrialsFlow_ReadRack(s32 player, s32 values[6]);

/**
 * Takes the rack a player chose.
 * @param values The entry of each column, below 0 for an empty one.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a rack the run refuses.
 */
int TrialsFlow_TakeRack(s32 player, const s32 values[6]);

/** Keeps the run with the racks it took and closes the weapon chooser, so the map stands again. */
int TrialsFlow_AfterRacks(void);

/** Fills the page of the items. */
void TrialsFlow_ReadBag(UI_SelectBag *bag);

/** Answers the page of the items: a square uses its item, and the strap and back return to the map. */
int TrialsFlow_BagAction(const MwuiAction *action);

/** Enters the room under the cursor and keeps the run. @return MOTECH_OK or the refusal of the run. */
int TrialsFlow_EnterMatch(void);

/** Takes the result of the round, credits the players and opens the trial results. */
void TrialsFlow_EndMatch(void);

/** Finds the page after the results: the map, or the list for a run that is over. */
int TrialsFlow_NextPage(void);

/** Leaves the match from the pause menu, which costs a life as a loss does. @return The page that follows. */
int TrialsFlow_LeaveMatch(void);

#endif
