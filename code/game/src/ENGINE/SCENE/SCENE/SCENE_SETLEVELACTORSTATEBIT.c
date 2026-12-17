#include "PORT/STORAGE_VIEW.H"
#include "COMMON/WORLDRECAT1B6A4.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "ENGINE/SCENE_SETLEVELACTORSTATEBIT.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/WORLD.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "TYPES.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"

/* SCENE_7.CPP */
extern s32 SetN64_GetPackSectionSize(s32 *table, s32 index);

void Scene_SetLevelActorStateBit(void *world, s32 index, s32 actorIndex, s32 enabled) {
    void *entry;
    struct Def *cond;
    void *levelResources;
    void *table;
    u8 *base1;
    u8 *base2;
    s32 mask;
    s32 idx;
    s32 idx2;

    if (((Shared_World *)world)->mode == 2) {
        return;
    }
    if (((Shared_World *)world)->level == index) {
#if __SIZEOF_POINTER__ > 4
        entry = (char *)&GUEST_GET(((LevelActorArrayView *)world)->actors, ActorLinkedControllerView *)[(s32)actorIndex];
#else
#line 34
        entry = (char *)&((LevelActorArrayView *)world)->actors[(s32)actorIndex];
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
        cond = GUEST_GET(((LevelActor *)entry)->definition, struct Def *);
#else
#line 35
        cond = (struct Def *)((LevelActor *)entry)->definition;
#endif
#line 36
        if ((u32) (cond->type - 9) < 2) {
            if (cond->flags & 0x200) {
                return;
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    levelResources = GUEST_GET(((Shared_World *)world)->bitSections, void *);
#else
#line 42
    levelResources = ((Shared_World *)world)->bitSections;
#endif
#line 43
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(levelResources, 0), (s32) index), 0);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    base1 = (u8 *) SetN64_GetPackSection(table, 1);
    base2 = base1;
    mask = 1 << (actorIndex & 7);
    if (enabled != 0) {
        idx = actorIndex;
        if ((s32) actorIndex < 0) {
            idx = actorIndex + 7;
        }
        base1[idx >> 3] |= mask;
        return;
    }
    idx2 = actorIndex;
    if (idx2 < 0) {
        idx2 += 7;
    }
    base2[idx2 >> 3] &= ~mask;
}

void Scene_SetRecordBitForLevel(Field_void_80 *worldState, s32 index, s32 recordBitIndex, s32 enabled) {
    void *table;
    u8 *base1;
    u8 *base2;
    s32 mask;
    s32 idx;
    s32 idx2;

#if __SIZEOF_POINTER__ > 4
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(worldState->value, void *), 0), index), 1);
#else
#line 72
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(worldState->value, 0), index), 1);
#endif
#line 73
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    base1 = (u8 *) SetN64_GetPackSection(table, 1);
    base2 = base1;
    mask = 1 << (recordBitIndex & 7);
    if (enabled != 0) {
        idx = recordBitIndex;
        if (recordBitIndex < 0) {
            idx = recordBitIndex + 7;
        }
        base1[idx >> 3] |= mask;
        return;
    }
    idx2 = recordBitIndex;
    if (idx2 < 0) {
        idx2 += 7;
    }
    base2[idx2 >> 3] &= ~mask;
}

void Scene_SetLevelRecordStateBit(void *world, struct LevelBitRecord *levelBitRecord, s32 recordIndex) {
    s32 bitIndex;
    void *levelResources;
    s32 levelIndex;
    void *table;
    u8 *base1;
    u8 *base2;
    s32 mask;
    s32 idx;
    s32 idx2;

    bitIndex = levelBitRecord->bitIndex;
#if __SIZEOF_POINTER__ > 4
    levelResources = GUEST_GET(((WorldSceneDispatchEnabledEntityTrigger *)(world))->levels, void *);
#else
#line 105
    levelResources = ((WorldSceneDispatchEnabledEntityTrigger *)(world))->levels;
#endif
#line 106
    levelIndex = ((WorldSceneDispatchEnabledEntityTrigger *)(world))->level;
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(levelResources, 0), levelIndex), 1);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    base1 = (u8 *) SetN64_GetPackSection(table, 1);
    base2 = base1;
    mask = 1 << (bitIndex & 7);
    if (recordIndex != 0) {
        idx = bitIndex;
        if (bitIndex < 0) {
            idx = bitIndex + 7;
        }
        base1[idx >> 3] |= mask;
        return;
    }
    idx2 = bitIndex;
    if (idx2 < 0) {
        idx2 += 7;
    }
    base2[idx2 >> 3] &= ~mask;
}

s32 Scene_TestLevelRecordStateBit(void *world, struct LevelBitRecord *levelBitRecord) {
    s32 bitIndex;
    void *levelResources;
    s32 levelIndex;
    void *table;
    u8 *recordBits;
    s32 mask;

    bitIndex = levelBitRecord->bitIndex;
#if __SIZEOF_POINTER__ > 4
    levelResources = GUEST_GET(((WorldSceneDispatchEnabledEntityTrigger *)(world))->levels, void *);
#else
#line 137
    levelResources = ((WorldSceneDispatchEnabledEntityTrigger *)(world))->levels;
#endif
#line 138
    levelIndex = ((WorldSceneDispatchEnabledEntityTrigger *)(world))->level;
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(levelResources, 0), levelIndex), 1);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    recordBits = (u8 *) SetN64_GetPackSection(table, 1);
    mask = 1 << (bitIndex & 7);
    if (bitIndex < 0) {
        bitIndex += 7;
    }
    return (recordBits[bitIndex >> 3] & mask) != 0;
}

void Scene_SetTriggerBitForLevel(Field_void_80 *worldState, s32 index, s32 triggerBitIndex, s32 enabled) {
    void *table;
    u8 *base1;
    u8 *base2;
    s32 mask;
    s32 idx;
    s32 idx2;

#if __SIZEOF_POINTER__ > 4
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(worldState->value, void *), 0), index), 2);
#else
#line 158
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(worldState->value, 0), index), 2);
#endif
#line 159
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    base1 = (u8 *) SetN64_GetPackSection(table, 1);
    base2 = base1;
    mask = 1 << (triggerBitIndex & 7);
    if (enabled != 0) {
        idx = triggerBitIndex;
        if (triggerBitIndex < 0) {
            idx = triggerBitIndex + 7;
        }
        base1[idx >> 3] |= mask;
        return;
    }
    idx2 = triggerBitIndex;
    if (idx2 < 0) {
        idx2 += 7;
    }
    base2[idx2 >> 3] &= ~mask;
}

void Scene_SetTriggerStateBit(void *world, void *trigger, s32 triggerIndex) {
    struct TriggerStateBitDescriptor *item = trigger;
    s32 bitIndex;
    void *levelResources;
    s32 levelIndex;
    void *table;
    u8 *base1;
    u8 *base2;
    s32 mask;
    s32 idx;
    s32 idx2;

    bitIndex = item->bitIndex;
#if __SIZEOF_POINTER__ > 4
    levelResources = GUEST_GET(((WorldSceneDispatchEnabledEntityTrigger *)(world))->levels, void *);
#else
#line 192
    levelResources = ((WorldSceneDispatchEnabledEntityTrigger *)(world))->levels;
#endif
#line 193
    levelIndex = ((WorldSceneDispatchEnabledEntityTrigger *)(world))->level;
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(levelResources, 0), levelIndex), 2);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    base1 = (u8 *) SetN64_GetPackSection(table, 1);
    base2 = base1;
    mask = 1 << (bitIndex & 7);
    if (triggerIndex != 0) {
        idx = bitIndex;
        if (bitIndex < 0) {
            idx = bitIndex + 7;
        }
        base1[idx >> 3] |= mask;
        return;
    }
    idx2 = bitIndex;
    if (idx2 < 0) {
        idx2 += 7;
    }
    base2[idx2 >> 3] &= ~mask;
}

s32 Scene_TestTriggerStateBit(Shared_World *world, void *trigger) {
    s32 bitIndex;
    void *levelResources;
    s32 levelIndex;
    void *table;
    u8 *stateBits;
    s32 mask;

    bitIndex = ((Record14 *)trigger)->reserved13;
#if __SIZEOF_POINTER__ > 4
    levelResources = GUEST_GET(world->bitSections, void *);
#else
#line 224
    levelResources = world->bitSections;
#endif
#line 225
    levelIndex = world->level;
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(levelResources, 0), levelIndex), 2);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    stateBits = (u8 *) SetN64_GetPackSection(table, 1);
    mask = 1 << (bitIndex & 7);
    if (bitIndex < 0) {
        bitIndex += 7;
    }
    return (stateBits[bitIndex >> 3] & mask) != 0;
}

/* Finds an identifier in the object's list and returns its mapped byte from the resource record, or -1 when absent. */
s32 Scene_GetTriggerCounterById(SceneTriggerCounterOwnerView *counterOwner, s32 counterId) {
    s32 i;
    void *record;
#if __SIZEOF_POINTER__ > 4
    Table *list = GUEST_GET(counterOwner->list, Table *);
#else
#line 241
    Table *list = counterOwner->list;
#endif
#line 242
    s32 count = list->count;
    s32 *ids = list->deltas;

    for (i = 0; i < count; i++) {
        if (ids[i] == counterId) {
#if __SIZEOF_POINTER__ > 4
            record = SetN64_GetPackSection(GUEST_GET(counterOwner->resource, void *), 1);
#else
#line 247
            record = SetN64_GetPackSection(counterOwner->resource, 1);
#endif
#line 248
            SetN64_GetPackSection(record, 0);
            return ((u8 *)SetN64_GetPackSection(record, 1))[i];
        }
    }
    return -1;
}

/* SCENE_8.CPP */
void Scene_DecrementTriggerCounter(void *world, s32 triggerIndex) {
    u8 *counter;
    void *counterSections;
#if __SIZEOF_POINTER__ > 4
    counterSections = SetN64_GetPackSection((GUEST_GET(((struct Field_void_80 *) ((s8 *) world))->value, void *)), 1);
#else
#line 259
    counterSections = SetN64_GetPackSection((((struct Field_void_80 *) ((s8 *) world))->value), 1);
#endif
#line 260
    SetN64_GetPackSection(counterSections, 0);
    counter = SetN64_GetPackSection(counterSections, 1) + triggerIndex;
    *counter -= 1;
}

/* SCENE_9.CPP */
extern s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value);

extern s32 SetN64_LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);

#undef g_cResource_UnpackRequestEntry
extern unsigned char g_cResource_UnpackRequestEntry[];
#define g_cResource_UnpackRequestEntry STORAGE_VIEW(g_cResource_UnpackRequestEntry, s32)

s32 Scene_TestTriggerCounterZero(void *world, s32 triggerIndex) {
    void *packSectionResult;
    u8 *result;

#if __SIZEOF_POINTER__ > 4
    packSectionResult = SetN64_GetPackSection((GUEST_GET(((struct Field_void_80 *) ((s8 *) world))->value, void *)), 1);
#else
#line 276
    packSectionResult = SetN64_GetPackSection((((struct Field_void_80 *) ((s8 *) world))->value), 1);
#endif
#line 277
    SetN64_GetPackSection(packSectionResult, 0);
    result = (u8 *)((char *)SetN64_GetPackSection(packSectionResult, 1)) + triggerIndex;
    return *result == 0;
}

void *Scene_RequestBinaryResourceByKey(Shared_World *world, s32 resourceId, s32 mode, s32 direct) {
    StridedTable *table;
    s32 idx;
    s32 resourceSize;
    s32 result;

#if __SIZEOF_POINTER__ > 4
    table = GUEST_GET(world->lookupTable, StridedTable *);
#else
#line 288
    table = world->lookupTable;
#endif
#line 289
    idx = Defs_FindSortedValue(table->data, table->count, resourceId);
    if (idx == -1) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    result = SetN64_LocatePackSection(GUEST_GET(world->lookupDirectory, void *), world->lookupBank, idx, &resourceSize);
#else
#line 293
    result = SetN64_LocatePackSection(world->lookupDirectory, world->lookupBank, idx, &resourceSize);
#endif
#line 294
    return Cache_RequestResource(0, result, result, resourceSize, mode, 0, &g_cResource_UnpackRequestEntry, &s_binaryBlockText, direct);
}

/* Starts a sound effect from the world's sound table: looks the id up (0 or unknown returns 0),
 * picks the effect's behaviour table (ids 5 and 7 have their own, everything else the default), sets
 * the loop/priority bits 0x4 or 0x18 from the id's range, and queues it through Cache_RequestResource. */
#undef g_cResource_UnpackRequestEntry
extern unsigned char g_cResource_UnpackRequestEntry[];
#define g_cResource_UnpackRequestEntry STORAGE_VIEW(g_cResource_UnpackRequestEntry, s32)
extern s32 g_scene_UnpackImagesWithLowBoostEntry;
extern s32 g_scene_UnpackImagesWithHighBoostEntry;
extern s32 s_graphicsetText;
s32 Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra) {
    s32 index;
    s32 *behaviour;
    s32 handle;
    s32 out;

    if (id == 0) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    index = Defs_FindSortedValue(GUEST_GET(world->resourceKindTable, struct SceneModelIdTable *)->entries, GUEST_GET(world->resourceKindTable, struct SceneModelIdTable *)->count, id);
#else
#line 311
    index = Defs_FindSortedValue(world->resourceKindTable->entries, world->resourceKindTable->count, id);
#endif
#line 312
    if (index == -1) {
        return 0;
    }
    switch (id) {
    case 5:
        behaviour = &g_scene_UnpackImagesWithLowBoostEntry;
        break;
    case 7:
        behaviour = &g_scene_UnpackImagesWithHighBoostEntry;
        break;
    default:
        behaviour = &g_cResource_UnpackRequestEntry;
        break;
    }
    switch (id) {
    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
    case 7:
    case 100:
    case 101:
    case 102:
    case 103:
    case 104:
        flags |= 0x18;
        break;
    default:
        flags |= 4;
        break;
    }
#if __SIZEOF_POINTER__ > 4
    handle = SetN64_LocatePackSection(GUEST_GET(world->resourceKindDirectory, void *), world->resourceKindBank, index, &out);
#else
#line 345
    handle = SetN64_LocatePackSection(world->resourceKindDirectory, world->resourceKindBank, index, &out);
#endif
#line 346
#if __SIZEOF_POINTER__ > 4
    return GUEST_WORD(s32, Cache_RequestResource(0, handle, handle, out, flags, GUEST_WORD(s32, world), behaviour, &s_graphicsetText, extra));
#else
#line 346
    return GUEST_WORD(int, Cache_RequestResource(0, handle, handle, out, flags, GUEST_WORD(int, world), behaviour, &s_graphicsetText, extra));
#endif
#line 347
}
