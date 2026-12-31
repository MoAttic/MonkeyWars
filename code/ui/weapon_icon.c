/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The engraved picture of a weapon. See weapon_icon.h.
 */
#include "ui/weapon_icon.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "assets/builtin_art.h"
#include "assets/pack_arsenal.h"
#include "qcommon/com_format.h"

/** The shapes of the weapons of the cartridge, by the badge of the loadout tables. */
static const struct {
    int badge;
    const char *name;
} k_shapes[] = {
    {169, "assault_rifle"}, {171, "mag_60"},        {172, "minigun"},   {177, "shotgun"},
    {179, "boomerang"},     {162, "chest_burster"}, {154, "emaciator"}, {155, "flare_gun"},
    {153, "freeze_gun"},    {170, "inflator"},      {174, "plasma_rifle"}, {176, "tek_crossbow"},
    {152, "grenades"},      {173, "napalm_gel"},    {175, "scorpion"},  {WEAPON_ICON_WARHAMMER, "base-warhammer"},
};

/** Finds the key of a pack weapon: its shape in the program when there is one, else its own icon. */
static bool pack_key(int picture, char out[WEAPON_ICON_KEY]) {
    char name[PACK_WEAPON_NAME_BYTES], path[sizeof BUILTIN_WEAPON_PICTURES + sizeof name + sizeof ".png"];
    const char *weapon = Pack_ArsenalName(PACK_WEAPON_FIRST + (picture - PACK_PICTURE_FIRST) / PACK_PICTURE_COUNT);
    if (weapon == nullptr) {
        return false;
    }
    Com_Text(name, sizeof name, "%s", weapon);
    char *colon = strchr(name, ':');
    if (colon != nullptr) {
        *colon = '-';
    }
    const bool held = Com_Format(path, sizeof path, "%s%s.png", BUILTIN_WEAPON_PICTURES, name) && Builtin_HasImage(path);
    return held ? Com_Format(out, WEAPON_ICON_KEY, "ink/ui/weapons/%s", name) : Com_Format(out, WEAPON_ICON_KEY, "etch/%d", picture);
}

bool WeaponIcon_Key(int badge, char out[WEAPON_ICON_KEY]) {
    for (size_t i = 0; i < sizeof k_shapes / sizeof k_shapes[0]; i++) {
        if (k_shapes[i].badge == badge) {
            return Com_Format(out, WEAPON_ICON_KEY, "ink/ui/weapons/%s", k_shapes[i].name);
        }
    }
    if (badge >= PACK_PICTURE_FIRST && pack_key(badge, out)) {
        return true;
    }
    (void)fprintf(stderr, "weapon icon: badge %d is of no weapon\n", badge);
    out[0] = '\0';
    return false;
}
