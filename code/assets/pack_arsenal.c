/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The row of pack weapons and the numbers of their pictures.
 */
#include "assets/pack_arsenal.h"

#include <string.h>

#include "assets/pack_unlock.h"

/** How many weapons a 16 bit number can name. */
enum { ROW_MOST = PACK_WEAPON_LAST - PACK_WEAPON_FIRST + 1 };

/**
 * Counts the weapons of the row, hidden ones among them.
 * @return The count.
 */
size_t Pack_ArsenalCount(void) {
    size_t count = 0;
    for (size_t p = 0; p < Pack_AdditiveCount(); ++p)
        count += Pack_AdditiveAt(p)->weapon_count;
    return count < ROW_MOST ? count : ROW_MOST;
}

/**
 * Finds the pack of a place.
 * @param index The place in the row, which receives the place in the pack.
 * @return The pack, nullptr past the end.
 */
static const Pack_Additive *pack_of(size_t *index) {
    if (*index >= ROW_MOST)
        return nullptr;
    for (size_t p = 0; p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        if (*index < pack->weapon_count)
            return pack;
        *index -= pack->weapon_count;
    }
    return nullptr;
}

/**
 * Gives a weapon by its place.
 * @param index The place in the row.
 * @return The weapon, nullptr past the end.
 */
const Pack_Weapon *Pack_ArsenalAt(size_t index) {
    const Pack_Additive *pack = pack_of(&index);
    return pack ? &pack->weapons[index] : nullptr;
}

/**
 * Gives a weapon by its number.
 * @param number The number.
 * @return The weapon, nullptr for a number that no pack weapon has.
 */
const Pack_Weapon *Pack_ArsenalByNumber(int number) {
    return number < PACK_WEAPON_FIRST ? nullptr : Pack_ArsenalAt((size_t)(number - PACK_WEAPON_FIRST));
}

/**
 * Finds the number of a weapon name.
 * @param name "<pack>:<id>".
 * @return The number, -1 for none.
 */
int Pack_ArsenalFind(const char *name) {
    const size_t count = name ? Pack_ArsenalCount() : 0;
    for (size_t i = 0; i < count; ++i) {
        const Pack_Weapon *weapon = Pack_ArsenalAt(i);
        if (weapon && strcmp(weapon->name, name) == 0)
            return PACK_WEAPON_FIRST + (int)i;
    }
    return -1;
}

/**
 * Names a weapon.
 * @param number The number.
 * @return "<pack>:<id>", nullptr for none.
 */
const char *Pack_ArsenalName(int number) {
    const Pack_Weapon *weapon = Pack_ArsenalByNumber(number);
    return weapon ? weapon->name : nullptr;
}

/**
 * Finds a weapon of one loadout slot that loaded and that the player has open.
 * @param slot The loadout slot.
 * @param nth Its place among the open weapons of the slot, from 0.
 * @return The number, -1 past the last one.
 */
int Pack_ArsenalOpen(Pack_WeaponSlot slot, size_t nth) {
    int number = PACK_WEAPON_FIRST;
    for (size_t p = 0; p < Pack_AdditiveCount(); ++p) {
        const Pack_Additive *pack = Pack_AdditiveAt(p);
        for (size_t i = 0; i < pack->weapon_count && number <= PACK_WEAPON_LAST; ++i, ++number) {
            const Pack_Weapon *weapon = &pack->weapons[i];
            if (weapon->hidden || weapon->spec.slot != slot || !Pack_EntryOpen(pack, PACK_LIST_WEAPONS, weapon->id))
                continue;
            if (nth-- == 0)
                return number;
        }
    }
    return -1;
}

/**
 * Hides a weapon that does not load, with the reason on stderr. It keeps its number, and no menu offers it.
 * @param number The number.
 * @param why The reason.
 */
void Pack_ArsenalHide(int number, const char *why) {
    const Pack_Weapon *weapon = Pack_ArsenalByNumber(number);
    if (weapon)
        Pack_EntryHide(weapon->pack, PACK_LIST_WEAPONS, weapon->id, why);
}

/**
 * Gives the file of a picture number.
 * @param picture The number, PACK_PICTURE_FIRST and up.
 * @return The pack path, nullptr for a number that names no picture.
 */
const char *Pack_ArsenalPicture(int picture) {
    if (picture < PACK_PICTURE_FIRST)
        return nullptr;
    const int from = picture - PACK_PICTURE_FIRST;
    const Pack_Weapon *weapon = Pack_ArsenalAt((size_t)(from / PACK_PICTURE_COUNT));
    if (!weapon)
        return nullptr;
    const char *const paths[PACK_PICTURE_COUNT] = {weapon->spec.icon, weapon->spec.alt_icon, weapon->spec.ammo_icon,
                                                   weapon->spec.crosshair};
    const char *path = paths[from % PACK_PICTURE_COUNT];
    return path[0] ? path : nullptr;
}
