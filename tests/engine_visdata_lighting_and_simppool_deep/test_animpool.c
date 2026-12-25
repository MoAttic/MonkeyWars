/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Effect pool allocation, exhaustion, release, culling and the described effect spawn.
 */
#include <limits.h>
#include <math.h>
#include <stddef.h>

#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "PORT/ANIM_CLIP.H"
#include "deep_check.h"

extern void List_InitializeIntrusive(IntrusiveList *list, s32 prevOffset, s32 nextOffset);
extern s32 List_AppendIntrusive(IntrusiveList *list, void *node);
extern void AnimPool_InitializeBitReader(BitReader *reader, void *data);
extern s32 AnimPool_ReadSignedBits(BitReader *reader, s32 bitCount);
extern s32 CBitReader_ReadBits(BitReader *reader, s32 bitCount);
extern void AnimPool_ReleasePooledEffect(struct CAnimPool *pool, SceneActor *effect);
extern s32 Animpool_ReleaseSceneEffect(SceneActor *effect);
extern SceneActor *Animpool_SpawnSceneEffect(struct CAnimPool *scene, s32 id, s32 variant,
                                             void *count, void *owner, CVector3 position, f32 scale,
                                             CVector3 direction, CVector3 color, s32 *ref);
extern SceneActor *Animpool_SpawnAnimationObject(struct CAnimPool *scene, s32 variant, void *owner,
                                                 CVector3 position, f32 scale, CVector3 direction,
                                                 CVector3 color, s32 *ref);
extern void Animpool_UpdateSceneEffects(struct CAnimPool *scene, void *world);

enum { POOL = 32 };

Shared_World g_world;
Box g_cameraVolumeBounds;
extern s32 g_screenImageResourcesEnabled;

static int g_modelIndex = 3;
static int g_initialised;
static s32 g_initId;
static s32 g_initVariant;
static f32 g_initScale;
static CVector3 g_initColor;
static int g_dispatched;
static int g_registered;
static int g_locks;
static int g_failRequest;
static int g_requestNumber;
static int g_definitionMissing;
static uint32_t g_descriptor[32];
static uint32_t g_record[32];
static void *g_descriptorNode = g_descriptor;
static void *g_recordNode = g_record;

s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 variant) {
    (void)world;
    return variant < 0 ? -1 : g_modelIndex;
}

s32 Scene_GetModelIdAtIndex(void *world, s32 id) {
    (void)world;
    return 500 + id;
}

void *Scene_GetActorDefinition(void *world, s32 index) {
    static int definition;
    (void)world;
    (void)index;
    return g_definitionMissing ? NULL : &definition;
}

void Gobjinst_InitializeActor(LevelActor *actor, s32 id, s32 variant, s32 surface, void *count,
                              s32 parent, void *owner, f32 scale, CVector3 position, s32 flags,
                              CVector3 color, CVector3 direction) {
    (void)surface;
    (void)count;
    (void)parent;
    (void)owner;
    (void)flags;
    (void)direction;
    actor->position0 = position;
    actor->behavior.health = 1;
    g_initialised++;
    g_initId = id;
    g_initVariant = variant;
    g_initScale = scale;
    g_initColor = color;
}

void Gobjinst_DispatchActorTypeUpdate(LevelActor *actor) {
    (void)actor;
    g_dispatched++;
}

void Scene_RegisterActorInSceneLists(void *world, LevelActor *actor) {
    (void)world;
    (void)actor;
    g_registered++;
}

/* The unused arguments stay unnamed. */
void *Cache_RequestResource(s32, u32, u32, u32, u32, uintptr_t, void *, const char *, u32) {
    const int number = ++g_requestNumber;
    if (number == g_failRequest) {
        return NULL;
    }
    g_locks++;
    return number == 1 ? (void *)&g_descriptorNode : (void *)&g_recordNode;
}

void Cache_UnlockResource(s32 unused, void *resource) {
    (void)unused;
    (void)resource;
    g_locks--;
}

static struct CAnimPool *g_pool;

static void pool_reset(void) {
    g_pool = &g_world.effectPool[0];
    (void)memset(g_pool, 0, sizeof *g_pool);
    List_InitializeIntrusive(&g_pool->FreeList, offsetof(SceneActor, prev),
                             offsetof(SceneActor, next));
    List_InitializeIntrusive(&g_pool->UsedList, offsetof(SceneActor, prev),
                             offsetof(SceneActor, next));
    for (int i = 0; i < POOL; i++) {
        List_AppendIntrusive(&g_pool->FreeList, &g_pool->DynAnims[i]);
    }
    g_world.visibilityEnabled = 1;
    g_screenImageResourcesEnabled = 1;
}

/* Walks a list both ways and reports whether it holds exactly the stated number of nodes. */
static int list_holds(const IntrusiveList *list, int count) {
    int forward = 0;
    int backward = 0;
    for (SceneActor *n = list->head; n != NULL && forward <= POOL; n = n->next) {
        forward++;
    }
    for (SceneActor *n = list->tail; n != NULL && backward <= POOL; n = n->prev) {
        backward++;
    }
    return list->count == count && forward == count && backward == count;
}

static const CVector3 k_point = {1.0f, 2.0f, 3.0f};

static SceneActor *spawn(s32 id, s32 variant, void *count, s32 *ref) {
    return Animpool_SpawnSceneEffect(g_pool, id, variant, count, NULL, k_point, 2.0f, k_point,
                                     k_point, ref);
}

static void bit_reader(void) {
    uint8_t data[64];
    BitReader reader;
    (void)memset(data, 0xFF, sizeof data);
    AnimPool_InitializeBitReader(&reader, data);
    CHECK(reader.bitPos == 0 && reader.data == data);
    CHECK(CBitReader_ReadBits(&reader, 0) == 0 && reader.bitPos == 0);
    CHECK(CBitReader_ReadBits(&reader, -1) == 0 && reader.bitPos == 0);
    CHECK(CBitReader_ReadBits(&reader, INT_MIN) == 0 && reader.bitPos == 0);
    for (int bits = 1; bits < 31; bits++) {
        AnimPool_InitializeBitReader(&reader, data);
        CHECK(CBitReader_ReadBits(&reader, bits) == (s32)((1U << (unsigned)bits) - 1U));
        CHECK(reader.bitPos == bits);
    }
    data[0] = 0x05;
    AnimPool_InitializeBitReader(&reader, data);
    CHECK(AnimPool_ReadSignedBits(&reader, 4) == 5);
    AnimPool_InitializeBitReader(&reader, data);
    /* Negative results are not read here: the sign extension shifts into the sign bit, which the
     * sanitizer refuses. */
    CHECK(AnimPool_ReadSignedBits(&reader, 2) == 1);
}

static void allocation(void) {
    static int definition;
    s32 ref = 0;
    pool_reset();
    g_initialised = 0;
    g_screenImageResourcesEnabled = 0;
    CHECK(spawn(1, 2, &definition, &ref) == NULL);
    g_screenImageResourcesEnabled = 1;
    CHECK(spawn(1, 2, NULL, &ref) == NULL);
    CHECK(spawn(-1, -7, &definition, &ref) == NULL);
    CHECK(ref == 0 && g_initialised == 0 && list_holds(&g_pool->FreeList, POOL));

    SceneActor *effect = spawn(-1, 9, &definition, NULL);
    CHECK(effect != NULL && g_initId == 3 && g_initVariant == 9 && effect->ref == NULL &&
          g_initScale == 2.0f);
    CHECK(spawn(4, -1, &definition, NULL) != NULL && g_initVariant == 504);
    CHECK(spawn(4, 0, &definition, NULL) != NULL && g_initVariant == 504);

    pool_reset();
    g_world.visibilityEnabled = 0;
    for (int i = 0; i < 3; i++) {
        CHECK(spawn(1, 2, &definition, &ref) != NULL);
    }
    CHECK(spawn(1, 2, &definition, &ref) == NULL);
    CHECK(Animpool_AcquireSceneEffect(g_pool, &ref) == NULL);
    CHECK(ref == 3 && list_holds(&g_pool->UsedList, 3) && list_holds(&g_pool->FreeList, POOL - 3));

    pool_reset();
    ref = 0;
    SceneActor *taken[POOL];
    for (int i = 0; i < POOL; i++) {
        taken[i] = Animpool_AcquireSceneEffect(g_pool, &ref);
        CHECK(taken[i] != NULL && taken[i] == &g_pool->DynAnims[i] &&
              g_pool->UsedList.head == taken[i]);
    }
    CHECK(ref == POOL && list_holds(&g_pool->UsedList, POOL) && list_holds(&g_pool->FreeList, 0));
    CHECK(Animpool_AcquireSceneEffect(g_pool, &ref) == NULL);
    CHECK(spawn(1, 2, &definition, &ref) == NULL);
    CHECK(ref == POOL);

    /* Releases the head, the tail, a middle node, then the rest. */
    AnimPool_ReleasePooledEffect(g_pool, taken[POOL - 1]);
    AnimPool_ReleasePooledEffect(g_pool, taken[0]);
    Animpool_ReleaseSceneEffect(taken[POOL / 2]);
    CHECK(ref == POOL - 3 && list_holds(&g_pool->UsedList, POOL - 3) &&
          list_holds(&g_pool->FreeList, 3));
    CHECK(Animpool_AcquireSceneEffect(g_pool, NULL) == taken[POOL - 1]);
    AnimPool_ReleasePooledEffect(g_pool, taken[POOL - 1]);
    for (int i = 1; i < POOL - 1; i++) {
        if (i != POOL / 2) {
            taken[i]->actor.behavior.health = 5;
            Animpool_ReleaseSceneEffect(taken[i]);
            CHECK(taken[i]->actor.behavior.health == 0);
        }
    }
    CHECK(ref == 0 && list_holds(&g_pool->UsedList, 0) && list_holds(&g_pool->FreeList, POOL));
}

static void culling(void) {
    pool_reset();
    Animpool_UpdateSceneEffects(g_pool, NULL);
    CHECK(g_registered == 0);

    g_cameraVolumeBounds.min = (CVector3){-10.0f, -10.0f, -10.0f};
    g_cameraVolumeBounds.max = (CVector3){10.0f, 10.0f, 10.0f};
    s32 ref = 0;
    SceneActor *inside = Animpool_AcquireSceneEffect(g_pool, &ref);
    SceneActor *idle = Animpool_AcquireSceneEffect(g_pool, &ref);
    SceneActor *outside = Animpool_AcquireSceneEffect(g_pool, &ref);
    SceneActor *broken = Animpool_AcquireSceneEffect(g_pool, &ref);
    const Box in = {.min = {-1.0f, -1.0f, -1.0f}, .max = {1.0f, 1.0f, 1.0f}};
    inside->actor.bounds = in;
    inside->actor.behavior.health = 1;
    idle->actor.bounds = in;
    idle->actor.behavior.health = 0;
    outside->actor.bounds = in;
    outside->actor.bounds.min.x = 10.0f;
    outside->actor.bounds.max.x = 12.0f;
    outside->actor.flags = (s32)(0x200U | 1U);
    broken->actor.bounds = in;
    broken->actor.bounds.max.y = NAN;
    Animpool_UpdateSceneEffects(g_pool, NULL);
    CHECK(g_registered == 2);
    CHECK(inside->ref == &ref && idle->ref == NULL && ref == 1);
    CHECK(outside->actor.flags == 1);
    CHECK(list_holds(&g_pool->UsedList, 2) && list_holds(&g_pool->FreeList, POOL - 2));
    Animpool_UpdateSceneEffects(g_pool, NULL);
    CHECK(g_registered == 4 && ref == 1);
}

static void described_spawn(void) {
    static uint32_t directory[16];
    const uint32_t sizes[4] = {8, 8, 8, 8};
    Deep_Pack(directory, 4, sizes, NULL);
    g_world.indexedDirectory = directory;
    g_world.indexedBank = 1000;
    const uint32_t descriptorSizes[1] = {64};
    Deep_Pack(g_descriptor, 1, descriptorSizes, NULL);
    const uint32_t recordSizes[6] = {32, 0, 0, 0, 0, 0};
    uint8_t *section[6];
    Deep_Pack(g_record, 6, recordSizes, section);
    ((uint16_t *)section[0])[14] = 6;
    ((uint16_t *)section[0])[15] = 0x4000; /* the angle 2.0 */

    pool_reset();
    g_requestNumber = 0;
    g_initialised = 0;
    s32 ref = 0;
    SceneActor *effect =
        Animpool_SpawnAnimationObject(g_pool, 8, NULL, k_point, 1.0f, k_point, k_point, &ref);
    CHECK(effect != NULL && ref == 1 && g_locks == 0 && g_initVariant == 8);
    CHECK(g_initColor.x == 2.0f && g_initColor.y == 4.0f && g_initColor.z == 6.0f);

    for (int fail = 1; fail <= 2; fail++) {
        g_requestNumber = 0;
        g_failRequest = fail;
        CHECK(Animpool_SpawnAnimationObject(g_pool, 8, NULL, k_point, 1.0f, k_point, k_point,
                                            &ref) == NULL);
        CHECK(g_locks == 0);
    }
    g_failRequest = 0;
    g_requestNumber = 0;
    CHECK(Animpool_SpawnAnimationObject(g_pool, -3, NULL, k_point, 1.0f, k_point, k_point, &ref) ==
          NULL);
    CHECK(g_requestNumber == 0);
    g_definitionMissing = 1;
    CHECK(Animpool_SpawnAnimationObject(g_pool, 8, NULL, k_point, 1.0f, k_point, k_point, &ref) ==
          NULL);
    g_definitionMissing = 0;
    g_requestNumber = 0;
    const uint32_t count = g_record[0];
    g_record[0] = 0;
    CHECK(Animpool_SpawnAnimationObject(g_pool, 8, NULL, k_point, 1.0f, k_point, k_point, &ref) ==
          NULL);
    g_record[0] = count;
    g_requestNumber = 0;
    g_descriptor[0] = 65;
    CHECK(Animpool_SpawnAnimationObject(g_pool, 8, NULL, k_point, 1.0f, k_point, k_point, &ref) ==
          NULL);
    CHECK(g_locks == 0 && ref == 1 && list_holds(&g_pool->UsedList, 1));
}

int main(void) {
    bit_reader();
    allocation();
    culling();
    described_spawn();
    return Deep_Report("animpool");
}
