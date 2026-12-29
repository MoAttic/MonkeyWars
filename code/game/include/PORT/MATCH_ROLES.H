/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who is the monkey of Frag Tag and who has the flag of Capture the Flag. The answers come from the seat flags and the
 * flag object of one MoTech match, code/modes/mode_roles.c. In every other match type nobody has a role.
 */
#ifndef PORT_MATCH_ROLES_H
#define PORT_MATCH_ROLES_H

#include <stdbool.h>

struct Shared_PlayerSettingsRecord;

/**
 * Starts the roles of a match, with no monkey and a free flag. Every match start calls it once the seats are filled.
 * @param kind g_currentResultMode.kind.
 */
void G_RolesStart(int kind);

/** Ends the roles, when the results or the menus take over from the match. */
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

/** Takes the flag from its carrier, who reached a base. The flag is free at once. */
void G_FlagCapture(const struct Shared_PlayerSettingsRecord *record);

/** Takes every role from a player that fell or starts a new round. The flag of a carrier is free at once. */
void G_RolesClear(const struct Shared_PlayerSettingsRecord *record);

#endif
