/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Whether an entry of an additive pack may be chosen. A pack is open as a whole unless it brings unlock steps.
 * Unlock All is on unless its source says otherwise, so every entry is open until the options turn it off. A list that the
 * pack marks as earned only never asks Unlock All.
 */
#ifndef PACK_UNLOCK_H
#define PACK_UNLOCK_H

#include "assets/pack_additive.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Answers whether Unlock All is on for one entry. */
typedef bool (*Pack_UnlockAllFn)(void *user, const char *pack, Pack_List list, const char *id);
/** Answers whether the player has done one step of a pack. */
typedef bool (*Pack_StepDoneFn)(void *user, const char *pack, const char *step);

/**
 * Sets who answers for the Unlock All switches. The progress of the steps stays as it is.
 * @param all The switch, nullptr for on everywhere.
 * @param user Handed to it.
 */
void Pack_UnlockSwitches(Pack_UnlockAllFn all, void *user);

/**
 * Sets who answers for the progress of the steps. The Unlock All switches stay as they are.
 * @param done The progress, nullptr for none done.
 * @param user Handed to it.
 */
void Pack_UnlockProgress(Pack_StepDoneFn done, void *user);

/**
 * The one question a menu or a draw asks.
 * @param pack The pack of the entry.
 * @param list The list the entry stands in.
 * @param id Its id.
 * @return true when the entry may be chosen.
 */
bool Pack_EntryOpen(const Pack_Additive *pack, Pack_List list, const char *id);

#ifdef __cplusplus
}
#endif

#endif
