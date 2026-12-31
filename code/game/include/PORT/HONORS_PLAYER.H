/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Player 1, the one player PLAYER AWARDS and CAREER STATS show. That is the player who finished the last match at the first
 * seat. Before the first match it is the first saved player on the Controller Pak of the first controller.
 */
#ifndef HONORS_PLAYER_H
#define HONORS_PLAYER_H

#include "COMMON/PLAYERPROFILES.H"

/** Forgets the player. */
void HonorsPlayer_Clear(void);

/**
 * Takes the player at the first seat.
 * @param record The profile record in host order, which is copied.
 */
void HonorsPlayer_Set(const Profile *record);

/** Looks for the player on the Controller Pak of the first controller when nobody has played yet. */
void HonorsPlayer_Refresh(void);

/**
 * Reads the record of the player.
 * @return The record, or nullptr when nobody has played and no player is saved.
 */
const Profile *HonorsPlayer_Record(void);

#endif
