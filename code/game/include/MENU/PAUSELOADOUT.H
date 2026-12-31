/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fighter and the loadout a console shows beside a menu page.
 */
#ifndef MENU_PAUSELOADOUT_H
#define MENU_PAUSELOADOUT_H

#include "COMMON/SHARED_GAMESLOT.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"

/**
 * Reads the weapon icons of the player who paused: the weapons the settings name, else those the character starts with.
 * @param record The settings of the player: a seat of the match, or the default record a lone player has.
 * @param weapons_out Receives the archive pictures of the weapons.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
int UI_Options_GetPauseLoadout(const struct Shared_PlayerSettingsRecord *record, int *weapons_out, int max_weapons);

/**
 * Reads the weapon icons of a seat on the mission tree: the weapons a run carries into its next match, the loadout the seat
 * chose for a two player trial, else the weapons of its character, which in a one player trial are the ones the player's profile
 * has unlocked.
 * @param player The seat, below IN_PLAYERS.
 * @param weapons_out Receives the archive pictures of the weapons.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons);

/** The most fighters a trial is played with. */
enum { MENU_TRIAL_FIGHTERS = 2 };

/**
 * Tells whether the trial in play is one for two, which stands a fighter in each bay of its console.
 * @return True in a two player trial and in a run for two.
 */
static inline bool Menu_TrialPair(void) {
    const TrialsRun *run = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH ? TrialsFlow_Run() : nullptr;
    const bool climbs = run != nullptr && run->seats == MENU_TRIAL_FIGHTERS;
    return g_gameSettings.controllerMode == 2 || climbs;
}

/**
 * Tells whether the arena of the trial in play floats in the box over its map (ui/screens/trial_box.h), beside a console with narrow
 * bays: in a trial for two and in every run. The arena of a one player trial stands in the lower bay.
 * @return True when it does, as the page says of the same trial.
 */
static inline bool Menu_TrialBox(void) {
    return Menu_TrialPair() || g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH;
}

/**
 * Finds the seats a trial is played from.
 * @param seats Receives them in seat order.
 * @return How many there are: at most one, or two in a trial for two.
 */
static inline int Menu_TrialSeats(int seats[MENU_TRIAL_FIGHTERS]) {
    const int wanted = Menu_TrialPair() ? MENU_TRIAL_FIGHTERS : 1;
    int count = 0;
    for (int i = 0; i < COM_SEAT_MAX && count < wanted; i++) {
        if (g_gameSettings.playerSettings[i].enabled == 1) {
            seats[count++] = i;
        }
    }
    return count;
}

#endif
