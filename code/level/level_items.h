/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The base things that the rows of spawns.json become. The actor builder and the nav builder share them. */
#ifndef LEVEL_ITEMS_H
#define LEVEL_ITEMS_H

#include <stdint.h>

/** The item kinds of spawns.json that this game can place. */
typedef enum LevelPickupKind { LEVEL_PICKUP_HEALTH, LEVEL_PICKUP_AMMO, LEVEL_PICKUP_WEAPON } LevelPickupKind;

/** The base actor definition of an item and the object id it hands out. */
typedef struct LevelPickup { uint16_t definition, object; } LevelPickup;

/** The flag and the first base of Capture the Flag, as the cartridge places them in the four levels it plays on. The other
 * bases count on from the first one in object and type and share its definition. Bots know every base by the first type. */
enum {
    LEVEL_FLAG_OBJECT = 184,
    LEVEL_FLAG_TYPE = 1603,
    LEVEL_FLAG_DEFINITION = 122,
    LEVEL_FLAG_PICKUP = 3031, /* the object id it hands out */
    LEVEL_BASE_OBJECT = 148,
    LEVEL_BASE_TYPE = 1619,
    LEVEL_BASE_DEFINITION = 76
};

/**
 * Picks the base item of one pack item.
 * @param kind Kind of the pack item.
 * @param turn Count of the items of this kind before it in its arena, from 0.
 * @return The base definition and object id. The items of a kind are taken in turn.
 */
static inline LevelPickup LevelPickup_Of(LevelPickupKind kind, uint32_t turn) {
    static const LevelPickup health = {149, 1722};
    static const LevelPickup ammo[] = {{147, 3014}, {146, 3012}, {148, 3016}};
    static const LevelPickup weapon[] = {{141, 2123}, {142, 2127}, {143, 2124}, {140, 2125}};
    if (kind == LEVEL_PICKUP_HEALTH)
        return health;
    return kind == LEVEL_PICKUP_AMMO ? ammo[turn % 3] : weapon[turn % 4];
}

#endif
