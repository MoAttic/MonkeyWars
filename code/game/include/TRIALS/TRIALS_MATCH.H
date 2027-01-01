/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The seam between a Trials run and the match of the cartridge.
 *
 * A room plays in play mode PLAY_MODE_TRIALS_GRAPH of g_gameSettings.controllerMode. It fills one Preset, and the match start
 * of the cartridge does the rest: Stage_StartConfiguredMatch takes the preset, Stage_PlaceStageOpponents seats the ally, the boss and
 * the bots, and Achieve_ApplyPlayerOptionOverrides hands the weapons of the seat record to the player.
 *
 * Bytes of the preset: opponents[i] is {character + 1, tier, side, 0}. The players are side 0, every opponent side 1. The goal stands
 * in score for frags and tags and in limit for a team. time holds the minutes and lives the falls that lose a boss match.
 */
#ifndef TRIALS_TRIALS_MATCH_H
#define TRIALS_TRIALS_MATCH_H

#include "COMMON/STATERECAT91.H"
#include "trials/trials_run.h"

/** Modes 0 to 4 are the cartridge's. A read that tests for mode 1 alone never sees this one, so a room pays no Rage Wars reward,
 * takes no profile level and always has the alternate fire of a weapon. */
enum { PLAY_MODE_TRIALS_GRAPH = 5 };

struct Shared_PlayerSettingsRecord;

/**
 * Fills a preset from a room. A boss of the cartridge or a champion comes first, then the bots, as Stage_PlaceStageOpponents needs them.
 * @param room The room.
 * @param preset Receives the preset.
 * @return MOTECH_OK or MOTECH_ERR_INVALID for a room with more fighters than a preset holds.
 */
int TrialsMatch_FillPreset(const TrialsRoom *room, Preset *preset);

/**
 * Enters the room under the cursor of the run in play: keeps the run, seeds the match, arms the players and fills the preset.
 * @return The preset, or nullptr when there is no room to enter.
 */
Preset *TrialsMatch_Start(void);

/**
 * Seeds the match of the room under the cursor, arms its players and fills its preset as TrialsMatch_Start does, and enters nothing: the run
 * stays on its map and no save is written. TrialsMatch_SeatOthers and TrialsMatch_SeatLooks then seat the same fighters as at the start.
 * @return The preset, or nullptr when there is no room to enter.
 */
Preset *TrialsMatch_Look(void);

/** Seats the ally, after the bots of the match before left and before those of this one sit down. */
void TrialsMatch_SeatOthers(void);

/** Gives the pack fighters of the room their looks, since a byte of the preset cannot hold their numbers, and a champion its health. */
void TrialsMatch_SeatLooks(void);

/** Hands what was brought to the players, once, in the first frame they stand in the arena. */
void TrialsMatch_Frame(void);

/**
 * Arms a seat with the weapons its fighter owns.
 * @param record The seat.
 */
void TrialsMatch_ArmOwn(struct Shared_PlayerSettingsRecord *record);

#endif
