/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ammunition pools of the pack weapons a player holds. Weapons whose pools have one id share the rounds, whichever
 * packs bring them. The ammunition of the arena fills a shared pool beside the store of the game that the pool falls back to.
 */
#ifndef WEAPONS_WEAPON_POOLS_H
#define WEAPONS_WEAPON_POOLS_H

#include <string.h>

#include "WEAPONS/WEAPON_RACK.H"
#include "assets/pack_weapon.h"

/**
 * Finds the rounds a player has of a pool.
 * @param player The player.
 * @param pool The pool.
 * @return Its place in SharedPlayer.pools, -1 for a pool the player never had in this round.
 */
static inline s32 Weapon_PoolPlace(const SharedPlayer *player, const Pack_AmmoPool *pool) {
    for (s32 place = 0; place < WEAPON_POOL_ROWS; place++) {
        if (player->pools[place].pool != NULL && strcmp(player->pools[place].pool->id, pool->id) == 0) {
            return place;
        }
    }
    return -1;
}

/**
 * Tells whether a mode of a weapon draws on a pool.
 * @param use The operations of the weapon.
 * @param pool The pool, NULL for none.
 * @return True when one does.
 */
static inline bool Weapon_DrawsOn(const WeaponOperations *use, const Pack_AmmoPool *pool) {
    for (size_t mode = 0; pool != NULL && mode < sizeof use->pools / sizeof use->pools[0]; mode++) {
        if (use->pools[mode] != NULL && strcmp(use->pools[mode]->id, pool->id) == 0) {
            return true;
        }
    }
    return false;
}

/**
 * Tells whether a player holds a weapon of a pool.
 * @param player The player.
 * @param pool The pool, NULL for none.
 * @return True when one is held.
 */
static inline bool Weapon_PoolUsed(const SharedPlayer *player, const Pack_AmmoPool *pool) {
    for (size_t place = 0; pool != NULL && place < WEAPON_PLACES; place++) {
        const WeaponHeld *held = &player->packs[place];
        if (held->record != NULL && held->owned != 0 && Weapon_DrawsOn(held->record->operations, pool)) {
            return true;
        }
    }
    return false;
}

/**
 * Tells whether the ammunition of a store of the game fills a pool that a player uses.
 * @param player The player.
 * @param held The rounds of the pool.
 * @param store The store of the game, 0 for bullets, 1 for energy and 2 for explosives.
 * @return True for a shared pool that falls back to the store.
 */
static inline bool Weapon_PoolFedBy(const SharedPlayer *player, const PoolHeld *held, s32 store) {
    static const Pack_AmmoStore stores[] = {PACK_AMMO_BULLETS, PACK_AMMO_ENERGY, PACK_AMMO_EXPLOSIVES};
    const bool known = store >= 0 && store < (s32)(sizeof stores / sizeof stores[0]);
    return known && held->pool != NULL && held->pool->fallback == stores[store] && Weapon_PoolUsed(player, held->pool);
}

/**
 * Tells whether ammunition of a store of the game would fill a pool of a player.
 * @param player The player.
 * @param store The store.
 * @return True when a pool that the store feeds has room.
 */
static inline bool Weapon_PoolsWant(const SharedPlayer *player, s32 store) {
    bool wants = false;
    for (size_t place = 0; place < WEAPON_POOL_ROWS; place++) {
        const PoolHeld *held = &player->pools[place];
        wants = wants || (Weapon_PoolFedBy(player, held, store) && held->rounds < (s32)held->pool->max);
    }
    return wants;
}

/**
 * Adds rounds to a pool, up to the most it holds.
 * @param held The rounds of the pool.
 * @param rounds How many.
 */
static inline void Weapon_PoolAdd(PoolHeld *held, u32 rounds) {
    const s32 sum = held->rounds + (s32)rounds, most = (s32)held->pool->max;
    held->rounds = (s16)(sum < most ? sum : most);
}

/**
 * Fills the pools of a player that ammunition of a store of the game feeds, each by its own pickup_amount.
 * @param player The player.
 * @param store The store.
 */
static inline void Weapon_PoolsRefill(SharedPlayer *player, s32 store) {
    for (size_t place = 0; place < WEAPON_POOL_ROWS; place++) {
        PoolHeld *held = &player->pools[place];
        if (Weapon_PoolFedBy(player, held, store)) {
            Weapon_PoolAdd(held, held->pool->pickup_amount);
        }
    }
}

#endif
