/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fighter and the loadout a console shows beside a menu page.
 */
#ifndef MENU_PAUSELOADOUT_H
#define MENU_PAUSELOADOUT_H

/**
 * Reads the portrait and the weapon icons of the seat the pause shows: the first human of the match, else its first seat.
 * @param portrait_out Receives the archive picture of the portrait or -1, or nullptr.
 * @param weapons_out Receives the archive pictures of the weapons, or nullptr.
 * @param max_weapons The most icons it takes.
 * @return How many icons were written.
 */
int UI_Options_GetPauseLoadout(int *portrait_out, int *weapons_out, int max_weapons);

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
