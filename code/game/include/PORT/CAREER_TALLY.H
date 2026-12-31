/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What a round counts for the career of a player beside the scores of the cartridge. The counts stand in the settings record
 * of the seat and start again with each round, as the kills and deaths do. An enemy is anyone but the player and a teammate.
 */
#ifndef PORT_CAREER_TALLY_H
#define PORT_CAREER_TALLY_H

#include <stdbool.h>

#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/SHARED_GAMESLOT.H"

/**
 * Tells whether two players are enemies.
 * @param one The record of a player.
 * @param other The record of another one.
 * @return False for the same player and for teammates.
 */
static inline bool Career_Enemies(const Shared_PlayerSettingsRecord *one, const Shared_PlayerSettingsRecord *other) {
    return one != other && (g_gameSettings.counters.teams == 0 || one->rank != other->rank);
}

/**
 * Counts a fall. Any fall ends the streak of the player that fell.
 * @param killer The record of the player that caused it, the victim itself for a suicide.
 * @param victim The record of the player that fell.
 * @param monkey The victim was the monkey of Frag Tag.
 */
static inline void Career_CountFall(Shared_PlayerSettingsRecord *killer, Shared_PlayerSettingsRecord *victim, bool monkey) {
    CareerTally *tally = &killer->career;
    victim->career.streak = 0;
    if (!Career_Enemies(killer, victim)) {
        return;
    }
    tally->killed++;
    tally->monkeys = (u16)(tally->monkeys + (monkey ? 1u : 0u));
    tally->streak++;
    if (tally->streak > tally->longest) {
        tally->longest = tally->streak;
    }
}

/**
 * Counts a shot chicken (PORT/CHICKEN.H), which is nobody's teammate and no part of a killstreak.
 * @param killer The record of the player that shot it.
 */
static inline void Career_CountChicken(Shared_PlayerSettingsRecord *killer) {
    killer->career.chickens++;
}

/**
 * Counts a body that burst into pieces.
 * @param killer The record of the player that caused it.
 * @param victim The record of the player that fell.
 */
static inline void Career_CountGib(Shared_PlayerSettingsRecord *killer, const Shared_PlayerSettingsRecord *victim) {
    if (Career_Enemies(killer, victim)) {
        killer->career.gibbed++;
    }
}

#endif
