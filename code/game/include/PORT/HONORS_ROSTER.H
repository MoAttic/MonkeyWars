/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The players PLAYER AWARDS and CAREER STATS show: the saved players of the Controller Paks that are plugged in. A pak
 * that several controllers share is listed once. G_BadgesChoices and G_BadgesNext of ui/screens/trials_screens.h step through
 * them.
 */
#ifndef HONORS_ROSTER_H
#define HONORS_ROSTER_H

#include <stdint.h>

#include "COMMON/PLAYERPROFILES.H"

/** Empties the list and puts the first place under the pages. */
void HonorsRoster_Clear(void);

/**
 * Adds a saved player.
 * @param pak The name of the pak as the pages show it.
 * @param record The profile record in host order.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a missing argument or MOTECH_ERR_FULL.
 */
int HonorsRoster_Add(const char *pak, const uint8_t *record);

/** Reads the list from the paks that are plugged in now. The player on show stays while the list still has that place. */
void HonorsRoster_Refresh(void);

/** @return How many saved players there are. */
int HonorsRoster_Count(void);

/**
 * Reads the record of a player of the list.
 * @param player The place in the list.
 * @return The record, or nullptr for a place the list has not.
 */
const Profile *G_HonorsRecord(int player);

/**
 * Names the pak of a player of the list. An empty list names the pak of the first controller that has one, or says why
 * there is none.
 * @param player The place in the list.
 * @return The words.
 */
const char *HonorsRoster_PakName(int player);

#endif
