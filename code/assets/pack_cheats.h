/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Unlock All switches of the additive packs, one for the characters and one for the weapons of each pack. A
 * switch is a saved cvar that starts on, and Pack_EntryOpen asks it. The Cheats page lists the packs that have one.
 */
#ifndef PACK_CHEATS_H
#define PACK_CHEATS_H

#include "assets/pack_unlock.h"
#include "motech/cvar.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What the Cheats page shows for one list of a pack. */
typedef enum Pack_Switch {
    PACK_SWITCH_NONE, /**< No row: the list is empty, has no switch or its pack allows none. */
    PACK_SWITCH_OPEN, /**< No step closes an entry of the list, so it is open as a whole and nothing turns. */
    PACK_SWITCH_OFF,
    PACK_SWITCH_ON
} Pack_Switch;

/**
 * Registers a switch for each list that a step closes and that its pack lets the player open, and makes Pack_EntryOpen ask
 * them. A saved value that is no switch goes back to on, which stderr names.
 * @param cvars The registry, which outlives the switches. nullptr lets go of the last one, and every switch is on again.
 * @return MOTECH_OK, or the refusal of the registry.
 */
int Pack_CheatsBind(MoTechCvarRegistry *cvars);

/**
 * Counts the packs that have a tab on the Cheats page: those with a row for either list.
 * @return The count.
 */
int Pack_CheatsCount(void);

/**
 * Gives the title of a pack that has a tab.
 * @param mod From 0, in order of pack id.
 * @return The title, nullptr outside the count.
 */
const char *Pack_CheatsTitle(int mod);

/**
 * Reads the switch of one list of a pack.
 * @param mod From 0, in order of pack id.
 * @param list The characters or the weapons.
 * @return The switch, PACK_SWITCH_NONE outside the count.
 */
Pack_Switch Pack_CheatsState(int mod, Pack_List list);

/**
 * Turns the switch of one list of a pack. The menus follow at once.
 * @param mod From 0, in order of pack id.
 * @param list The characters or the weapons.
 * @param on True to open every entry, false to leave them to their steps.
 * @return MOTECH_OK, MOTECH_ERR_UNSUPPORTED for a list with nothing to turn, or the refusal of the registry.
 */
int Pack_CheatsSet(int mod, Pack_List list, bool on);

#ifdef __cplusplus
}
#endif

#endif
