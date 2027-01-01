/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who is the monkey of Frag Tag and who has the flag of Capture the Flag. The answers come from the seat flags and the
 * flag object of the MoTech match that plays a match type of the cartridge, code/modes/mode_roles.c. PORT/MATCH_SCORE.H counts
 * its scores. In every other match type nobody has a role.
 */
#ifndef PORT_MATCH_ROLES_H
#define PORT_MATCH_ROLES_H

#include <stdbool.h>
#include <stdint.h>

struct Shared_PlayerSettingsRecord;

/**
 * Starts the match of a match type of the cartridge, with no monkey, a free flag and the limits that the match counters hold.
 * For a mode of the menus it ends the match before. Every match start calls it once the seats and the counters are filled.
 * @param kind g_currentResultMode.kind.
 */
void G_RolesStart(int kind);

/** Ends the match and its roles, when the results or the menus take over. How it ended stays known until the next start. */
void G_RolesEnd(void);

/** Tells whether the match is Frag Tag. */
bool G_FragTagRuns(void);

/** Tells whether the match is Capture the Flag. */
bool G_CaptureRuns(void);

/** Tells whether a player is a monkey of Frag Tag. */
bool G_IsMonkey(const struct Shared_PlayerSettingsRecord *record);

/** Tells whether a player carries the flag of Capture the Flag. */
bool G_HasFlag(const struct Shared_PlayerSettingsRecord *record);

/** Tells whether the others hunt a player, as a monkey or as the carrier of the flag. */
bool G_IsHunted(const struct Shared_PlayerSettingsRecord *record);

/** Tells whether any player carries the flag. */
bool G_FlagIsCarried(void);

/** Tells whether the flag waits for a player. A match without a flag never has a free one. */
bool G_FlagIsFree(void);

/**
 * Tells whether a spawner of the arena may offer an item. The flag waits for a player in Capture the Flag, and a monkey of Frag
 * Tag alone takes the Retaliation. An arena plays other match types too, where either would lie with no use.
 * @param item The object id of the item.
 * @return False for an item that nobody in the match could take. True for every other item.
 */
bool G_RolesOfferItem(int32_t item);

/** Makes a player of Frag Tag a monkey. */
void G_MonkeyMark(const struct Shared_PlayerSettingsRecord *record);

/** Makes a monkey a fighter again. */
void G_MonkeyFree(const struct Shared_PlayerSettingsRecord *record);

/**
 * Gives a free flag to a player that reaches it.
 * @param record The record of the player.
 * @return False, changing nothing, while a player carries the flag and in a match without one.
 */
bool G_FlagClaim(const struct Shared_PlayerSettingsRecord *record);

/** Takes the flag from its carrier, who reached a base, for a capture of the player and its team. The flag is free at once. */
void G_FlagCapture(const struct Shared_PlayerSettingsRecord *record);

/** Takes every role from a player that fell or starts a new round. The flag of a carrier is free at once. */
void G_RolesClear(const struct Shared_PlayerSettingsRecord *record);

#endif
