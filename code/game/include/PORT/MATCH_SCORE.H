/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The scores and the end of a match type of the cartridge. The MoTech match of PORT/MATCH_ROLES.H counts them, and the
 * settings records and the match counters show what it holds. During a mode of the menus no call here does anything.
 */
#ifndef PORT_MATCH_SCORE_H
#define PORT_MATCH_SCORE_H

#include <stdbool.h>
#include <stdint.h>

#include "qcommon/com_seat.h"

struct Shared_PlayerSettingsRecord;

/**
 * Counts a fall for the killer and its team. A match that is over counts none.
 * @param victim The record of the player that fell.
 * @param killer The record of the player that caused it, the victim itself for a suicide.
 */
void G_MatchFall(const struct Shared_PlayerSettingsRecord *victim, const struct Shared_PlayerSettingsRecord *killer);

/** Takes the score and every role from a player that starts a new round. Its team keeps what the player earned for it. */
void G_MatchResetSeat(const struct Shared_PlayerSettingsRecord *record);

/**
 * Moves the match to the clock of the match counters and judges it on each whole tick.
 * @param people One bit for the settings record of each person and of the partner of a Trial.
 * @return True when the match is over, by time or at its goal.
 */
bool G_MatchClock(Com_SeatMask people);

/**
 * Judges the match now, between two ticks too. In a Trial the winner reaches humanWon.
 * @param people One bit for the settings record of each person and of the partner of a Trial.
 * @return True when a side reached the goal of the match, now or before.
 */
bool G_MatchReached(Com_SeatMask people);

/** Tells whether the last match ended at its goal. The results ask this when the match itself is gone. */
bool G_MatchEndedAtGoal(void);

#endif
