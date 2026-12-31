/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The weapons that the additive packs bring, numbered for the game. All of them stand in one row, by pack id and then
 * by their order in pack.json. The row is read from the accepted packs on each call, so it cannot grow stale.
 */
#ifndef PACK_ARSENAL_H
#define PACK_ARSENAL_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_additive.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Pack weapons take numbers from PACK_WEAPON_FIRST on. A player holds a weapon number in 16 signed bits, which gives
 * PACK_WEAPON_LAST. */
enum { PACK_WEAPON_FIRST = 64, PACK_WEAPON_LAST = INT16_MAX };

/** The pictures of a weapon that a page or the match can show. */
typedef enum Pack_WeaponPicture {
    PACK_PICTURE_ICON, PACK_PICTURE_ALT_ICON, PACK_PICTURE_AMMO, PACK_PICTURE_ALT_AMMO, PACK_PICTURE_CROSSHAIR, PACK_PICTURE_COUNT
} Pack_WeaponPicture;

/* A picture has a number too, beside the numbers of the game's own sprites: PACK_PICTURE_FIRST, then PACK_PICTURE_COUNT for
 * each weapon of the row, up to PACK_PICTURE_LAST. */
enum {
    PACK_PICTURE_FIRST = 0x100000,
    PACK_PICTURE_LAST = PACK_PICTURE_FIRST + (PACK_WEAPON_LAST - PACK_WEAPON_FIRST + 1) * PACK_PICTURE_COUNT - 1
};

/**
 * Counts the weapons of the row, hidden ones among them.
 * @return The count.
 */
size_t Pack_ArsenalCount(void);

/**
 * Gives a weapon by its place.
 * @param index The place in the row.
 * @return The weapon, nullptr past the end.
 */
const Pack_Weapon *Pack_ArsenalAt(size_t index);

/**
 * Gives a weapon by its number.
 * @param number The number.
 * @return The weapon, nullptr for a number that no pack weapon has.
 */
const Pack_Weapon *Pack_ArsenalByNumber(int number);

/**
 * Finds the number of a weapon name.
 * @param name "<pack>:<id>".
 * @return The number, -1 for none and for a weapon of a pack that is off.
 */
int Pack_ArsenalFind(const char *name);

/**
 * Names a weapon.
 * @param number The number.
 * @return "<pack>:<id>", nullptr for none.
 */
const char *Pack_ArsenalName(int number);

/**
 * Counts the weapons of some keys that loaded and that the player has open.
 * @param keys The keys.
 * @return The count.
 */
size_t Pack_ArsenalOpenCount(Pack_Keys keys);

/**
 * Finds a weapon of some keys that loaded and that the player has open. The weapons of a group stand together.
 * @param keys The keys.
 * @param nth Its place among them, from 0.
 * @return The number, -1 past the last one.
 */
int Pack_ArsenalOpen(Pack_Keys keys, size_t nth);

/**
 * Hides a weapon that does not load, with the reason on stderr. It keeps its number, and no menu offers it.
 * @param number The number.
 * @param why The reason.
 */
void Pack_ArsenalHide(int number, const char *why);

/**
 * Gives the file of a picture number.
 * @param picture The number, PACK_PICTURE_FIRST and up.
 * @return The pack path, nullptr for a number that names no picture.
 */
const char *Pack_ArsenalPicture(int picture);

/**
 * Gives the number of a picture.
 * @param number The number of a pack weapon.
 * @param picture Which one.
 * @return The picture number.
 */
static inline int Pack_ArsenalPictureOf(int number, Pack_WeaponPicture picture) {
    return PACK_PICTURE_FIRST + (number - PACK_WEAPON_FIRST) * PACK_PICTURE_COUNT + (int)picture;
}

#ifdef __cplusplus
}
#endif

#endif
