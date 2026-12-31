/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The weapons a player holds, whoever brings them. The weapons of the cartridge have the numbers 0 to
 * WEAPON_COUNT - 1 and stand in SharedPlayer.slots. A pack weapon has a number from 64 on and stands in SharedPlayer.packs, one
 * for each place of the wheel, with its record. All code asks here for a record, a place or a weapon, so no loop knows how many
 * weapons there are.
 */
#ifndef WEAPONS_WEAPON_RACK_H
#define WEAPONS_WEAPON_RACK_H

#include <stddef.h>

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WEAPON_RECORD.H"
#include "PORT/QUICKMATCH.H"

/**
 * Finds the pack weapon of a number among those a player holds.
 * @param player The player, NULL for nobody.
 * @param number The weapon number.
 * @return What the player holds, also after it was used up until its place is given away. NULL for none.
 */
static inline const WeaponHeld *Weapon_Held(const SharedPlayer *player, s32 number) {
    if (player == NULL || number < WEAPON_COUNT) {
        return NULL;
    }
    for (size_t place = 0; place < WEAPON_PLACES; place++) {
        if (player->packs[place].record != NULL && player->packs[place].number == number) {
            return &player->packs[place];
        }
    }
    return NULL;
}

/**
 * Finds the record of a weapon.
 * @param player The player who holds it. A weapon of the cartridge needs none.
 * @param number The weapon number.
 * @return The record, NULL for no weapon and for a pack weapon the player never held.
 */
static inline WeaponRecord *Weapon_Info(const SharedPlayer *player, s32 number) {
    if (number >= 0 && number < WEAPON_COUNT) {
        return g_weaponInfoByType[number];
    }
    const WeaponHeld *held = Weapon_Held(player, number);
    return held != NULL ? held->record : NULL;
}

/** The spinFrame of a weapon that names no image: its animated surfaces run by the game clock (R_VARIATION_CYCLE). */
enum { WEAPON_IMAGE_CYCLE = -1 };

/** The images the blades of a spinning weapon turn through. */
enum { WEAPON_BLADE_IMAGES = 8 };

/**
 * Gives a weapon actor the states and the turn of the weapon in hand, and starts its animated surfaces. Every weapon that
 * comes to the hand passes here, at a spawn as at a switch.
 * @param player The player, whose selectedWeapon is new.
 * @param fire The weapon state of the player.
 */
static inline void Weapon_Bind(SharedPlayer *player, struct Dest *fire) {
    const WeaponRecord *info = Weapon_Info(player, player->selectedWeapon);
    fire->table = info->states;
    fire->updateAngle = info->update;
    player->spinFrame = WEAPON_IMAGE_CYCLE;
}

/** The title of the weapon in hand, for the message of a switch. */
static inline void *Weapon_Title(const SharedPlayer *player) {
    return *(void **)Weapon_Info(player, player->selectedWeapon)->name;
}

/**
 * Tells which place of the wheel a weapon fills.
 * @param player The player.
 * @param number The weapon number.
 * @return 0 to 7, or -1 for a weapon the player does not hold.
 */
static inline s32 Weapon_PlaceOf(const SharedPlayer *player, s32 number) {
    if (number >= 0 && number < WEAPON_COUNT) {
        return player->slots[number].category;
    }
    const WeaponHeld *held = Weapon_Held(player, number);
    return held != NULL && held->owned != 0 ? (s32)(held - player->packs) : -1;
}

/**
 * Finds the weapon at a place of the wheel.
 * @param player The player.
 * @param place 0 to 7.
 * @return The weapon number, or -1 for an empty place.
 */
static inline s32 Weapon_InPlace(const SharedPlayer *player, s32 place) {
    for (s32 number = 0; number < WEAPON_COUNT; number++) {
        if (player->slots[number].category == place) {
            return number;
        }
    }
    return place >= 0 && place < WEAPON_PLACES && player->packs[place].owned != 0 ? player->packs[place].number : -1;
}

/** The place of the wheel the melee weapon stands at. */
enum { WEAPON_PLACE_MELEE = 0 };

/**
 * Finds the melee weapon of a player, which needs no rounds and is what is left when every gun is dry.
 * @param player The player.
 * @return The weapon at the melee place, the Warhammer for a player with none there.
 */
static inline s32 Weapon_Melee(const SharedPlayer *player) {
    const s32 number = Weapon_InPlace(player, WEAPON_PLACE_MELEE);
    return number >= 0 ? number : WEAPON_MELEE_WARHAMMER;
}

/**
 * Takes a weapon away from a player. The record of a pack weapon stays until its place is given away, so the hands can still
 * put it down.
 * @param player The player.
 * @param number The weapon number.
 */
static inline void Weapon_Drop(SharedPlayer *player, s32 number) {
    if (number >= 0 && number < WEAPON_COUNT) {
        player->slots[number].kind = 0;
        player->slots[number].category = -1;
        return;
    }
    const s32 place = Weapon_PlaceOf(player, number);
    if (place >= 0) {
        player->packs[place].owned = 0;
    }
}

/** The operations of a pack weapon, NULL for one of the cartridge and for none. */
static inline const WeaponOperations *Weapon_Operations(const SharedPlayer *player, s32 number) {
    const WeaponHeld *held = Weapon_Held(player, number);
    return held != NULL ? held->record->operations : NULL;
}

/** The picture number of a weapon for the wheel, for OnScreen_DrawSpriteResource. */
static inline s32 Weapon_Icon(const SharedPlayer *player, const WeaponRecord *record) {
    if (record->operations == NULL) {
        return record->fields.resourceId;
    }
    return player->weapon.behavior.fireMode == 2 ? record->operations->altIcon : record->operations->icon;
}

#endif
