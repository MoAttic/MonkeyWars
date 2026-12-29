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

static f32 high_half(u32 bits) {
    f32 value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

/* The middle of a packed range: the high half of the word is its low end and the low half its width. A mark takes no draw
 * from the stream of the match. */
static f32 range_middle(u32 packed) {
    return high_half(packed & 0xFFFF0000U) + 0.5f * high_half(packed << 16U);
}

static bool is_blood_sprite(const EffectEntry *entry) {
    const bool sprite = entry->rangeModeFlag == 0 && entry->textureId >= 0;
    return sprite && (entry->flags & EFFECT_BLOOD_COLORS) != 0U;
}

FxBloodPicture Fx_BloodPictureOf(void *resource) {
    FxBloodPicture widest = {0};
    s32 first = 0;
    s32 last = -1;

    if (resource == NULL) {
        G_Fatal("a blood mark is laid with no effect pack loaded");
    }
    EffectKeys *groups = GetPackSection(resource, EFFECT_KEYS);
    const EffectBlock *records = GetPackSection(resource, EFFECT_RECORDS);
    if (Defs_FindSortedGroupRange(groups->keys, groups->count, EFFECT_SPLASH, &first, &last) == 0) {
        G_Fatal("the effect pack has no effect %d, the splash of a hit on flesh", EFFECT_SPLASH);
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
        G_Fatal("effect %d has no sprite in the blood color", EFFECT_SPLASH);
    }
    return widest;
}
