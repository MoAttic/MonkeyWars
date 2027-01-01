/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The items to carry that lie in the arenas of The Netherscape.
 */
#include "TRIALS/TRIALS_DROPS.H"

#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RESULTS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_ITEMS.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "motech/status.h"

/** What the first byte of a pickup holds, and the flag of one that a spawner placed. */
enum { PICKUP_ACTIVE = 3, PICKUP_SPAWNED = 8 };

/** The drops of the match that were drawn. */
static uint32_t s_drawn;

/**
 * Finds the run whose arenas hold items to carry.
 * @return The run, or nullptr in any match outside The Netherscape.
 */
static TrialsRun *climb_in_play(void) {
    TrialsRun *run = g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH ? TrialsFlow_Run() : nullptr;
    return run != nullptr && run->provider->endless ? run : nullptr;
}

/** Starts the draws of a match over, so the same match drops the same items. */
void TrialsDrops_Begin(void) {
    s_drawn = 0;
}

/**
 * Draws whether a drop is an item to carry, as a spawner is about to place it.
 * @param item The item id of the drop.
 * @return The item to place instead, or TRIALS_NO_ITEM for the drop itself.
 */
TrialsItem TrialsDrops_Draw(s32 item) {
    const TrialsRun *run = climb_in_play();
    const bool common = Pickup_FindWeapon(item) != nullptr || Pickup_FindHealth(item) != nullptr;
    return run != nullptr && common ? TrialsRun_DrawDrop(run, s_drawn++) : TRIALS_NO_ITEM;
}

/**
 * Tells which item to carry lies at a pickup.
 * @param pickup The pickup, or nullptr for none.
 * @return The item, or TRIALS_NO_ITEM for a plain pickup.
 */
TrialsItem TrialsDrops_Lying(const void *pickup) {
    const SceneEffect *effect = pickup;
    if (effect == nullptr || climb_in_play() == nullptr || effect->active != PICKUP_ACTIVE) {
        return TRIALS_NO_ITEM;
    }
    return ((u32)effect->flags & PICKUP_SPAWNED) != 0 ? (TrialsItem)(effect->carried - 1) : TRIALS_NO_ITEM;
}

/**
 * Tells whether a player can take an item to carry: a player of the run, its bot included, while the bag has a place for it.
 * @param player The player.
 * @param item The item.
 * @return True when it is so.
 */
bool TrialsDrops_MayTake(const SharedPlayer *player, TrialsItem item) {
    const TrialsRun *run = climb_in_play();
    bool member = false;
    for (int i = 0; run != nullptr && i < run->seats; i++) {
        member = member || player->record == TrialsFlow_Seat(i);
    }
    return member && TrialsRun_CanPick(run, item);
}

/**
 * Puts an item to carry into the bag of the run and tells the player.
 * @param player The player.
 * @param item The item.
 * @return 1, or 0 when TrialsDrops_MayTake is false, which changes nothing.
 */
s32 TrialsDrops_Take(SharedPlayer *player, TrialsItem item) {
    if (!TrialsDrops_MayTake(player, item) || TrialsRun_Pick(climb_in_play(), item) != MOTECH_OK) {
        return 0;
    }
    const TrialsItemLook *look = TrialsItem_Look(item);
    const PickupHeader head = {.label = &look->message, .id = (s16)look->pickup};
    Pickup_ShowFeedback(player, &head);
    return 1;
}
