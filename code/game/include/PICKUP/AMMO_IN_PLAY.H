/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Whether a weapon of the match can fire from a store of ammunition: 0 bullets, 1 energy and 2 explosives. The weapons
 * of the match are those the fighters hold and those that lie in the arena. A Trial of the cartridge takes all ammunition.
 */
#ifndef PICKUP_AMMO_IN_PLAY_H
#define PICKUP_AMMO_IN_PLAY_H

#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RESULTS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/PACK_ARMS.H"
#include "WEAPONS/WEAPON_RACK.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "assets/pack_arsenal.h"

extern s32 InstHdr_GetActorType(void *prop);
extern void *GetPackSection(void *table, s32 index);

/** The stores a pickup fills, and the play modes of the cartridge Trials with one and two players. */
enum { AMMO_STORES = 3, AMMO_MODE_TRIAL = 1, AMMO_MODE_TRIAL_PAIR = 2 };

/** Tells whether a pack weapon draws on a store: through its pool when it has one, else by its own store. */
static inline bool Ammo_PackDraws(const Pack_AmmoPool *pool, Pack_AmmoStore own, s32 store) {
    static const Pack_AmmoStore stores[AMMO_STORES] = {PACK_AMMO_BULLETS, PACK_AMMO_ENERGY, PACK_AMMO_EXPLOSIVES};
    return (pool != NULL ? pool->fallback : own) == stores[store];
}

/** Tells whether a mode of a held weapon fires from a store. */
static inline bool Ammo_HeldFires(const SharedPlayer *player, s32 number, s32 store) {
    const WeaponRecord *record = Weapon_Info(player, number);
    if (record == NULL) {
        return false;
    }
    if (record->operations != NULL) {
        for (size_t mode = 0; mode < sizeof record->operations->pools / sizeof record->operations->pools[0]; mode++) {
            const Pack_AmmoPool *pool = record->operations->pools[mode];
            if (pool != NULL && Ammo_PackDraws(pool, PACK_AMMO_NONE, store)) {
                return true;
            }
        }
    }
    /* Each class leads with the number of its store. */
    const void *const classes[] = {record->classes.weaponClass, record->classes.alternateClass, record->classes.thirdClass};
    bool fires = false;
    for (size_t mode = 0; mode < 3; mode++)
        fires = fires || (classes[mode] != NULL && *(const s16 *)classes[mode] == store);
    return fires;
}

/** Tells whether a weapon in hand or in the rack of a fighter fires from a store. */
static inline bool Ammo_RackFires(const SharedPlayer *player, s32 store) {
    bool fires = Ammo_HeldFires(player, player->selectedWeapon, store);
    for (s32 number = 0; number < WEAPON_COUNT; number++)
        fires = fires || (player->slots[number].category >= 0 && Ammo_HeldFires(player, number, store));
    for (size_t place = 0; place < WEAPON_PLACES; place++) {
        const WeaponHeld *held = &player->packs[place];
        fires = fires || (held->record != NULL && held->owned != 0 && Ammo_HeldFires(player, held->number, store));
    }
    return fires;
}

/** Tells whether the weapon that lies at an item of the arena fires from a store. An item that is no weapon fires from none. */
static inline bool Ammo_LyingFires(void *item, s32 store) {
    const PickupPowerupRow *row = Pickup_FindPowerup(InstHdr_GetActorType(item));
    if (row == NULL) {
        return false;
    }
    const s32 number = PackArms_Lying(item);
    if (number < 0) {
        return row->ammoSlot == store;
    }
    const Pack_Weapon *weapon = Pack_ArsenalByNumber((int)number);
    if (weapon == NULL) {
        return false;
    }
    const Pack_AmmoPool *second = weapon->spec.modes[1].pool;
    return Ammo_PackDraws(weapon->spec.ammo.pool, weapon->spec.ammo.store, store) ||
           (second != NULL && Ammo_PackDraws(second, PACK_AMMO_NONE, store));
}

/** Tells whether a weapon that lies in the arena fires from a store: one placed in a sector or one that was spawned. */
static inline bool Ammo_ArenaFires(s32 store) {
    bool fires = false;
    for (s32 i = 0; !fires && i < g_world.sectorCount; i++) {
        const struct CacheResourceNode *sector = g_world.sectors[i].resource;
        SceneStaticSection *section = GetPackSection(sector->data, 1);
        for (s32 item = 0; !fires && item < section->count; item++) {
            struct StaticObject *placed = &section->statics[item];
            fires = placed->state == 3 && ((u32)placed->flags & 1U) == 0 && Ammo_LyingFires(placed, store);
        }
    }
    for (SceneEffect *node = g_world.system11778.head; !fires && node != NULL; node = (SceneEffect *)node->next) {
        fires = node->active == 3 && ((u32)node->flags & 1U) == 0 && Ammo_LyingFires(node, store);
    }
    return fires;
}

/** Tells whether the match is a Trial of the cartridge. */
static inline bool Ammo_CartridgeTrial(void) {
    return g_gameSettings.controllerMode == AMMO_MODE_TRIAL || g_gameSettings.controllerMode == AMMO_MODE_TRIAL_PAIR;
}

/**
 * Tells whether any weapon of this match can fire from a store.
 * @param store 0 for bullets, 1 for energy and 2 for explosives.
 * @return True when a fighter holds such a weapon or one lies in the arena, and always in a Trial of the cartridge.
 */
static inline bool Ammo_InPlay(s32 store) {
    if (Ammo_CartridgeTrial()) {
        return true;
    }
    if (store < 0 || store >= AMMO_STORES) {
        return false;
    }
    /* A seat that never entered the match has no rack to count. */
    bool fires = false;
    for (const SharedPlayer *fighter = g_gameSession.menu->m_ActiveList.head; !fires && fighter != NULL; fighter = fighter->next)
        fires = Ammo_RackFires(fighter, store);
    return fires || Ammo_ArenaFires(store);
}

/** Tells whether a pack of ammunition is taken: a store it fills is in play. A cartridge Trial takes any pack. */
static inline bool Ammo_BundleInPlay(const PickupBundleRow *row) {
    bool wanted = Ammo_CartridgeTrial();
    for (s32 store = 0; store < AMMO_STORES; store++)
        wanted = wanted || (row->ammo[store] > 0 && Ammo_InPlay(store));
    return wanted;
}

#endif
