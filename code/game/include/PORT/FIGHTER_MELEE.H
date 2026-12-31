/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which fighters have melee weapons alone. The draw of Quickmatch and the category of character select ask this one rule.
 */
#ifndef PORT_FIGHTER_MELEE_H
#define PORT_FIGHTER_MELEE_H

#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/QUICKMATCH.H"
#include "TYPES.H"
#include "assets/pack_cast.h"

extern struct Model *Scene_FindActorDefinition(Shared_World *, s32, s32);

/**
 * Tells whether a fighter has melee weapons alone. The model of a character lists its weapons by slot, and a pack character has those
 * of its base body.
 * @param number The number of a character of the cartridge or of a pack.
 * @return 1 for one whose slots hold melee weapons alone, 0 for any other and for a model the world does not hold.
 */
static inline int Fighter_IsMeleeOnly(int number) {
    static constexpr s32 CHARACTER_KIND = 11;
    const s32 body = number >= PACK_CHARACTER_FIRST ? (s32)FIGHTER_BODY_CHARACTER : (s32)number;
    const struct Model *model = Scene_FindActorDefinition(&g_world, CHARACTER_KIND, body);
    return model != nullptr && Weapon_SlotsAreMeleeOnly(model->slots, (int)(sizeof model->slots / sizeof model->slots[0]));
}

#endif
