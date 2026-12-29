/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The search of the effect pack for the picture of the blood marks. FX/FX_BLOODPICTURE.H tells which it is. */
#include <stddef.h>
#include <string.h>

#include "FX/FX_BLOODPICTURE.H"

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "DEFS/DEFS.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GETPACKSECTION.H"

/* The sections of the effect pack, and the cells of a scale record that hold the size a sprite starts with. */
enum { EFFECT_KEYS = 1, EFFECT_RECORDS = 2, SCALE_X = 0, SCALE_Y = 2, SCALE_BOTH = 4 };

/* The keys of the groups, one for each record, in the order of the records. */
typedef struct EffectKeys {
    s32 header;
    s32 count;
    u32 keys[];
} EffectKeys;

/**
 * Reads a float whose low half is lost.
 * @param bits The high half of the float, in the high half of the word.
 * @return The float.
 */
static f32 high_half(u32 bits) {
    f32 value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

/**
 * Finds the middle of a packed range. A mark takes no draw from the stream of the match.
 * @param packed The high half of the low end, then the high half of the width.
 * @return The middle.
 */
static f32 range_middle(u32 packed) {
    return high_half(packed & 0xFFFF0000U) + 0.5f * high_half(packed << 16U);
}

/**
 * Tells whether a record shows a sprite in the blood color.
 * @param entry The record, its model resolved.
 * @return True for a sprite that takes the blood color.
 */
static bool is_blood_sprite(const EffectEntry *entry) {
    const bool sprite = entry->rangeModeFlag == 0 && entry->textureId >= 0;
    return sprite && (entry->flags & EFFECT_BLOOD_COLORS) != 0U;
}

/**
 * Finds the picture of the blood marks. A pack whose splatter has no blood sprite stops the game.
 * @param resource The effect pack of the world.
 * @return The widest sprite of the splatter that takes the blood color.
 */
FxBloodPicture Fx_BloodPictureOf(void *resource) {
    FxBloodPicture widest = {0};
    s32 first = 0;
    s32 last = -1;

    if (resource == NULL) {
        G_Fatal("a blood mark is laid with no effect pack loaded");
    }
    EffectKeys *groups = GetPackSection(resource, EFFECT_KEYS);
    const EffectBlock *records = GetPackSection(resource, EFFECT_RECORDS);
    if (Defs_FindSortedGroupRange(groups->keys, groups->count, EFFECT_SPLATTER, &first, &last) == 0) {
        G_Fatal("the effect pack has no effect %d, the splatter of blood", EFFECT_SPLATTER);
    }
    for (s32 i = first; i <= last; ++i) {
        const EffectEntry *entry = &records->entries[i];
        if (!is_blood_sprite(entry)) {
            continue;
        }
        const u32 *scale = Effect_PackRef(resource, entry->scaleRef);
        const f32 both = range_middle(scale[SCALE_BOTH]);
        const f32 half_width = range_middle(scale[SCALE_X]) * both;
        if (half_width > widest.half_width) {
            widest = (FxBloodPicture){entry, half_width, range_middle(scale[SCALE_Y]) * both};
        }
    }
    if (widest.entry == NULL) {
        G_Fatal("effect %d has no sprite in the blood color", EFFECT_SPLATTER);
    }
    return widest;
}
