/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The engraved picture of a weapon: the image key of the shape a steel tile has cut into it.
 *
 * The program carries a shape for every weapon of the loadout page and for the melee weapons of the Turok packs, 78 by 30 texels under
 * textures/ui/weapons. Any other pack weapon is cut from the icon its pack brings.
 */
#ifndef UI_WEAPON_ICON_H
#define UI_WEAPON_ICON_H

#ifdef __cplusplus
extern "C" {
#endif

/** The bytes of a key, with its NUL. */
enum { WEAPON_ICON_KEY = 64 };

/** The badge of the Warhammer: its picture on the weapon wheel. The menu archive holds no record of it. */
enum { WEAPON_ICON_WARHAMMER = 3000 };

/**
 * Finds the engraved picture of a badge.
 * @param badge The archive record of a weapon, WEAPON_ICON_WARHAMMER or the picture number of a pack weapon.
 * @param out Receives the image key: "ink/ui/weapons/<name>" for a shape of the program, "etch/<number>" for the icon of a pack.
 * @return False for a badge of no weapon, which stderr names.
 */
bool WeaponIcon_Key(int badge, char out[WEAPON_ICON_KEY]);

#ifdef __cplusplus
}
#endif

#endif
