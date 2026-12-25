/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fighter and the loadout a console shows beside a menu page.
 */
#ifndef MENU_PAUSELOADOUT_H
#define MENU_PAUSELOADOUT_H

struct Shared_PlayerSettingsRecord;

/**
 * Reads the weapon icons of the player who paused: the weapons the settings name, else those the character starts with.
 * @param record The settings of the player: a seat of the match, or the default record a lone player has.
 * @param weapons_out Receives the archive pictures of the weapons.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
int UI_Options_GetPauseLoadout(const struct Shared_PlayerSettingsRecord *record, int *weapons_out, int max_weapons);

/**
 * Reads the weapon icons of a seat on the mission tree: the loadout it chose for a two player trial, else the weapons of its
 * character, which in a one player trial are the ones the player's profile has unlocked.
 * @param player The seat, 0 to 3.
 * @param weapons_out Receives the archive pictures of the weapons.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons);

#endif
