/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef BLOOD_PACK_H
#define BLOOD_PACK_H
/**
 * @module An effect pack made for the tests of the blood marks. Its splatter holds a small blood sprite, the wide one that the
 * marks show, a wider sprite of no blood and a wider model. A wider blood sprite stands in another effect.
 */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "FX/FX_BLOODPICTURE.H"

#include <stddef.h>
#include <string.h>

enum { BLOOD_PACK_RECORDS = 5, BLOOD_PACK_WIDE = 2, BLOOD_PACK_TEXTURE = 7, BLOOD_PACK_NOTHING = 0xFFFF };

/** The flag of a picture that is stored as its left half. */
#define BLOOD_PACK_MIRROR_S 0x100U

/** Half the size of the wide sprite: 20 to 24 by 10, both times 2. */
static const float BLOOD_PACK_HALF_WIDTH = 44.0f, BLOOD_PACK_HALF_HEIGHT = 20.0f;

typedef struct BloodPack {
    u32 sections, offsets[3], end;
    u32 scales[BLOOD_PACK_RECORDS][9];
    u8 colors[16];                       /* of the wide sprite: its white end, then its black end */
    struct Shared_ParticleEvents events; /* what a shot does to each thing it strikes. All of it is nothing */
    s32 key_header, key_count;
    u32 keys[BLOOD_PACK_RECORDS];
    s32 record_header, record_count;
    EffectEntry records[BLOOD_PACK_RECORDS];
} BloodPack;

/** Packs a range as the cartridge does: the high halves of its low end and of its width. */
static inline u32 BloodPack_Range(float low, float width) {
    u32 first, second;
    memcpy(&first, &low, sizeof first);
    memcpy(&second, &width, sizeof second);
    return (first & 0xFFFF0000U) | (second >> 16U);
}

/** Fills one record and its sizes. */
static inline void BloodPack_Record(BloodPack *pack, int index, u32 key, EffectEntry entry, float width) {
    entry.ribbonId = -1;
    entry.scaleRef = (u32)((size_t)index * sizeof pack->scales[0]);
    pack->keys[index] = key;
    pack->records[index] = entry;
    pack->scales[index][0] = BloodPack_Range(width, 0.0f);
    pack->scales[index][2] = BloodPack_Range(10.0f, 0.0f);
    pack->scales[index][4] = BloodPack_Range(2.0f, 0.0f);
}

/** Makes the pack anew. */
static inline BloodPack BloodPack_Make(void) {
    BloodPack pack = {.sections = 3,
                      .offsets = {offsetof(BloodPack, scales), offsetof(BloodPack, key_header), offsetof(BloodPack, record_header)},
                      .end = sizeof(BloodPack),
                      .colors = {200, 10, 20, 40, 0, 5},
                      .key_count = BLOOD_PACK_RECORDS,
                      .record_count = BLOOD_PACK_RECORDS};
    BloodPack_Record(&pack, 0, EFFECT_SPLATTER - 1, (EffectEntry){.flags = EFFECT_BLOOD_COLORS, .textureId = 5}, 90.0f);
    BloodPack_Record(&pack, 1, EFFECT_SPLATTER, (EffectEntry){.flags = EFFECT_BLOOD_COLORS, .textureId = 6}, 8.0f);
    BloodPack_Record(&pack, BLOOD_PACK_WIDE, EFFECT_SPLATTER,
                     (EffectEntry){.flags = EFFECT_BLOOD_COLORS | BLOOD_PACK_MIRROR_S,
                                   .textureId = BLOOD_PACK_TEXTURE,
                                   .colorRef = offsetof(BloodPack, colors) - offsetof(BloodPack, scales)},
                     20.0f);
    pack.scales[BLOOD_PACK_WIDE][0] = BloodPack_Range(20.0f, 4.0f);
    BloodPack_Record(&pack, 3, EFFECT_SPLATTER, (EffectEntry){.textureId = 8}, 100.0f);
    BloodPack_Record(&pack, 4, EFFECT_SPLATTER, (EffectEntry){.flags = EFFECT_BLOOD_COLORS, .rangeModeFlag = 9}, 100.0f);
    for (int i = 0; i < 14; ++i) pack.events.particles[i] = pack.events.effects[i] = pack.events.sounds[i] = BLOOD_PACK_NOTHING;
    return pack;
}

#endif
