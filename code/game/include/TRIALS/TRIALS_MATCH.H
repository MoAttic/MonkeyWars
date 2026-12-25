/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The seam between a Trials run and the match of the cartridge.
 *
 * A room plays in play mode PLAY_MODE_TRIALS_GRAPH of g_gameSettings.controllerMode. It fills one Preset, and the match start
 * of the cartridge does the rest: Stage_StartConfiguredMatch reads the preset, Stage_PlaceStageOpponents seats the bots and the
 * boss, and Achieve_ApplyPlayerOptionOverrides hands the weapons of the seat record to the player.
 *
 * Bytes of the preset: opponents[i] is {character + 1, tier, team, 0}. The human is team 0, every opponent team 1. score is the
 * goal, time the minutes and lives the respawns.
 */
#ifndef TRIALS_TRIALS_MATCH_H
#define TRIALS_TRIALS_MATCH_H

#include <stdbool.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/STATERECAT91.H"
#include "trials/trials_run.h"
#include "ui/mwui_input.h"

/** Modes 0 to 4 are the cartridge's. A read that tests for mode 1 alone never sees this one, so a room pays no Rage Wars reward,
 * takes no profile level and always has the alternate fire of a weapon. */
enum { PLAY_MODE_TRIALS_GRAPH = 5 };

/* ---- slice Launch, src/TRIALS/TRIALS_MATCH.c ---- */

/**
 * Fills a preset from a room. A boss comes first, then the bots, as Stage_PlaceStageOpponents needs them.
 * @return MOTECH_OK or MOTECH_ERR_INVALID for more than TRIALS_ROOM_BOTS fighters.
 */
int TrialsMatch_FillPreset(const TrialsRoom *room, Preset *preset);

/** Seats the player with the weapons of the run, sets the arena and the mode and opens the start notice, screen 25. */
int TrialsMatch_Launch(TrialsRun *run);

/** The preset of the room in play. Stage_StartConfiguredMatch takes it in this play mode. */
Preset *TrialsMatch_Preset(void);

/** Seeds the match from TrialsRun_MatchSeed, after G_MatchReseed. Then it makes the two event draws G_MatchReseed makes. */
void TrialsMatch_Reseed(void);

/** Tells whether the falls of the player count: a mode 5 match whose preset holds lives. Mode 4 keeps its own rule. */
bool TrialsMatch_CountsFalls(void);

/** The end of the round: hands the result to the run and sweeps to the page that follows. */
void TrialsMatch_OpenResult(void);

/* ---- slice Lifeline, src/TRIALS/TRIALS_LIFELINE.c ---- */

/**
 * Seats the ally on the highest free seat after the opponents, on team 0 with the hard tier, and keeps it out of the round as
 * the posse of Tal Set is kept. Called for every room but Frag Tag, because the seat models load with the arena.
 */
void TrialsLifeline_SeatAlly(void);
/** Tells whether a seat waits outside the round. Player_InitializePlayerPool leaves such a seat on the free list. */
bool TrialsLifeline_IsReserve(int seat);

/** Uses the lifeline of a slot in the match and spends it when it worked. The bind and the pause menu both call it. */
int TrialsLifeline_Use(int slot);

/**
 * Tells whether two fighters are on one side: the same team in a team match, or the player and the ally in any room. The four
 * places that compare teams to pick a target or to cancel damage ask this instead.
 */
bool Match_SameSide(const SharedPlayer *a, const SharedPlayer *b);

/** The seat a frag counts for: the player's own seat for a frag of the ally, else the seat itself. */
Shared_PlayerSettingsRecord *Match_CreditSeat(SharedPlayer *killer);

/** Brings a fighter from the free list into the round. The posse of Tal Set and the ally both enter through it. */
void Player_EnterRound(SharedPlayer *player, s32 character, s32 spawn);

/* ---- slice Flow, src/TRIALS/TRIALS_FLOW.c ---- */

/** The run in play, or nullptr. One player, one run. */
TrialsRun *TrialsFlow_Run(void);

/**
 * Reads the progress a seat brings to a one player Trial, in the steps of Player_GetLevelProgress. A mod fighter brings its own
 * from TrialsStore_Fighter and never the one of the character its body plays as. In src/ACHIEVE/RESULTS/ACHIEVE_RECORDTRIAL.c.
 */
s32 Achieve_FighterProgress(s32 seat);

/** Answers the Trials list, the map in a run and the climb pages. */
int TrialsFlow_Action(int owner, const MwuiAction *action);

#endif
