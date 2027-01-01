/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The items to carry that lie in the arenas of The Netherscape. One of TRIALS_DROP_SHARE drops of ammunition and health is one.
 * A player of the run who takes it puts it into the bag of the run, which the players share, and it is used from the map for a later match.
 * No other match has any: the Trials of the cartridge, the maps of packs and every match of its own keep their drops.
 */
#ifndef TRIALS_TRIALS_DROPS_H
#define TRIALS_TRIALS_DROPS_H

#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "trials/trials_run.h"

/** Starts the draws of a match over, so the same match drops the same items. */
void TrialsDrops_Begin(void);

/**
 * Draws whether a drop is an item to carry, as a spawner is about to place it.
 * @param item The item id of the drop.
 * @return The item to place instead, or TRIALS_NO_ITEM for the drop itself.
 */
TrialsItem TrialsDrops_Draw(s32 item);

/**
 * Tells which item to carry lies at a pickup.
 * @param pickup The pickup, or nullptr for none.
 * @return The item, or TRIALS_NO_ITEM for a plain pickup.
 */
TrialsItem TrialsDrops_Lying(const void *pickup);

/** Tells whether a player can take an item to carry: a player of the run, its bot included, while the bag has a place for it. */
bool TrialsDrops_MayTake(const SharedPlayer *player, TrialsItem item);

/**
 * Puts an item to carry into the bag of the run and tells the player.
 * @return 1, or 0 when TrialsDrops_MayTake is false, which changes nothing.
 */
s32 TrialsDrops_Take(SharedPlayer *player, TrialsItem item);

#endif
