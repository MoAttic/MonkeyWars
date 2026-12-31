/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A slot of the effect pool starts clean. The real spawn and release run over a fake effect pack with one template for each
 * kind that the spawn treats apart, in every attachment mode and every list. Each is spawned into an untouched slot and
 * again into the same slot after it was freed and filled with 0xA5. The two must match in every byte. */
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "MENU/ITEMS/BATCH/BATCH.H"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "test_check.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

extern void Particle_Release(EffectSystem *, Shared_Particle *);

enum { KINDS = 10, POISON = 0xA5 };
static const u32 KIND[KINDS] = {1, 2, 34, 45, 79, 95, 96, 104, 257, 296};

/* The pack as GetPackSection reads it: the section count, the offset of each section and the end. */
static struct {
    u32 sections, offsets[3], end;
    struct {
        u32 range[16]; /* every offset, turn, scale, direction, wave and colour range: all zero */
        struct EffectParams general[KINDS];
        struct EffectMotion motion;
        struct Shared_ParticleEvents impact;
    } records;
    struct {
        s32 header, count;
        u32 keys[KINDS];
    } keys;
    struct {
        s32 header, count;
        EffectEntry entries[KINDS];
    } templates;
} s_pack;

static EffectSystem s_pool;
static LevelActor s_owner;
static uint32_t s_stopped;

void Textload_LocateTextureResource(u32 *bits, s32 texture) {
    bits[0] = (u32)texture;
    bits[1] = 0;
}

int S_EventStop(uint32_t voice) {
    s_stopped = voice;
    return 0;
}

static void fake_pack(void) {
    static const s8 modes[] = {0, 1, 2, 3, 4, 5, 6};

    s_pack.sections = 3;
    s_pack.offsets[0] = offsetof(__typeof__(s_pack), records);
    s_pack.offsets[1] = offsetof(__typeof__(s_pack), keys);
    s_pack.offsets[2] = offsetof(__typeof__(s_pack), templates);
    s_pack.end = sizeof s_pack;
    memset(&s_pack.records.impact, 0xFF, sizeof s_pack.records.impact); /* no event and no contact callback */
    s_pack.keys.count = s_pack.templates.count = KINDS;
    for (int i = 0; i < KINDS; ++i) {
        s_pack.keys.keys[i] = KIND[i];
        s_pack.records.general[i] = (struct EffectParams){.lifeBase = 100, .chance = 100, .groupMode = 3, .countBase = 1,
                                                          .listIndex = (s8)(i % 3), .attachmentMode = modes[i % 7]};
        s_pack.templates.entries[i] = (EffectEntry){
            .textureId = 5, .ribbonId = -1, .lightId = -1, .playerMask = 3,
            .impactRef = offsetof(__typeof__(s_pack.records), impact),
            .physicsRef = offsetof(__typeof__(s_pack.records), motion),
            .generalRef = (u32)(offsetof(__typeof__(s_pack.records), general) + (size_t)i * sizeof(struct EffectParams))};
    }
}

static Shared_Particle *spawn(u32 kind, CVector3 *aim) {
    const CVector3 still = {0.0f, 0.0f, 0.0f}, place = {1.0f, 2.0f, 3.0f};
    const CQuatern turn = {0.0f, 0.0f, 0.0f, 1.0f};

    Test_Check(Particle_SpawnEffectGroup(&s_pool, &s_owner, &s_owner, NULL, NULL, (s32)kind, still, turn, place, aim, 0, 1) == 1,
               "a call spawns its one effect");
    return s_pool.last;
}

/* Fills a free slot with the poison. Its links and what the pool set up at its start stay. */
static void poison(Shared_Particle *slot) {
    const Shared_Particle kept = *slot;

    memset(slot, POISON, sizeof *slot);
    slot->list = kept.list;
    slot->last = kept.last;
    slot->next = kept.next;
    slot->inst.kind = kept.inst.kind;
    slot->inst.definition = kept.inst.definition;
}

static void test_reused_slot_holds_no_old_byte(void) {
    static Shared_Particle clean;
    CVector3 target = {4.0f, 5.0f, 6.0f};

    for (int i = 0; i < KINDS; ++i) {
        for (int aimed = 0; aimed < 2; ++aimed) {
            memset(&s_pool, 0, sizeof s_pool);
            Batch_InitSlotPool(&s_pool, &s_pack);
            Shared_Particle *first = spawn(KIND[i], aimed ? &target : NULL);
            memcpy(&clean, first, sizeof clean);
            Particle_Release(&s_pool, first);
            Test_Check(s_pool.free.head == first, "the slot goes back to the head of the pool");
            poison(first);
            s_stopped = 0;
            Test_Check(spawn(KIND[i], aimed ? &target : NULL) == first, "the next spawn takes the freed slot");
            Test_Check(s_stopped == 0xA5A5A5A5U, "the voice left in the slot ends");
            Test_Check(memcmp((const unsigned char *)first, (const unsigned char *)&clean, sizeof clean) == 0,
                       "no byte of the earlier effect is left");
        }
    }
}

int main(void) {
    s_owner.kind = 1;
    fake_pack();
    g_world.batchSlotPool.resource = &s_pack; /* the release reads the event sounds of an effect from here */
    test_reused_slot_holds_no_old_byte();
    puts("fx_slot_start: ok");
    return 0;
}
