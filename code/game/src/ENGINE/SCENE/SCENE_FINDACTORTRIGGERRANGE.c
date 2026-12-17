#include "COMMON/WORLDRECAT1B6A4.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/PACKED.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "TYPES.H"
#include "SYSTEM/DEFS.H"
#include "COMMON/APPROACHLOCATION.H"
extern s32 SetN64_LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);

/* The callee takes both vectors as CVector3, in XMM registers. The Triples hold the same three words. */
extern void * SetN64_SpawnModelEffect(void *, void *, s32, CVector3, CVector3, s32, f32);
#define SetN64_SpawnModelEffect(a, b, c, rotation, position, owner, lifetime) \
    SetN64_SpawnModelEffect(a, b, c, *(CVector3 *)&(rotation), *(CVector3 *)&(position), owner, lifetime)
#line 15


extern f32 Region_GetPolygonHeight(void *, f32, f32);

extern f32 Graphu64_GetTrianglePlaneHeight(void *node, f32 x, f32 z);

extern s32 SetN64_GetDirectoryEntry(s32 *directory, s32 bankOffset, s32 level);

extern void Link_ActivateTrigger(void *trigger);

void Scene_SpawnUnrotatedEffect(s32 worldAddress, s32 ownerId, Triple position, s32 modelId, f32 lifetime) {
    Triple zero;

    zero.x = 0;
    zero.y = 0;
    zero.z = 0;
#if __SIZEOF_POINTER__ > 4
    SetN64_SpawnModelEffect(&(GUEST_PTR(worldAddress, Shared_World *))->system11778, 0, modelId, zero, position, ownerId, lifetime);
#else
#line 31
    SetN64_SpawnModelEffect(&((Shared_World *)worldAddress)->system11778, 0, modelId, zero, position, ownerId, lifetime);
#endif
#line 32
}

void *Scene_ResolveFloorPolygon(void *triangle, CVector3 *position) {
    f32 lower;
    f32 upper;
    f32 value;

    if (triangle != 0 &&
        Region_IsPointInTriangleXZ(triangle, position->x,
                          position->z) != 0) {
        if (!(((Triangle *)triangle)->flags & 0x40)) {
            return triangle;
        }
        lower = Region_GetPolygonHeight(triangle,
            position->x, position->z);
        upper = Graphu64_GetTrianglePlaneHeight(triangle,
            position->x, position->z);
        value = position->y;
        if (lower <= value && value <= upper) {
            return triangle;
        }
    }
    return GUEST_PTR(Scene_FindFloorPolygon(&g_world, position), void *);
#line 55
}

/* Searches the counted pointer list at offset 0x1B620 of a world record for the first entry whose definition id at 0x18->0xC equals the given id, returning it or null. */







SceneDefinitionActorView *Scene_FindSwitchByDefinitionId(World *world, s32 id) {
    s32 i;
    SceneDefinitionActorView *found = 0;

    for (i = 0; i < world->count; i++) {
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(GUEST_GET(world->list[i], struct SceneDefinitionActorView *)->def, MenuActorInputView *)->input == id) {
#else
#line 70
        if (world->list[i]->def->input == id) {
#endif
#line 71
#if __SIZEOF_POINTER__ > 4
            found = GUEST_GET(world->list[i], SceneDefinitionActorView *);
#else
#line 71
            found = world->list[i];
#endif
#line 72
            break;
        }
    }
    return found;
}

void Scene_LocateTextureResource(void *world, s32 sectionIndex, s32 *resourceAddressOutput, s32 *sectionSizeOut) {
    *resourceAddressOutput = SetN64_LocatePackSection(GUEST_PTR((((struct SceneCounterPairView *) ((s8 *) world))->packDirectory), void *), (((struct SceneCounterPairView *) ((s8 *) world))->packBankOffset), sectionIndex, sectionSizeOut);
#line 80
}

s32 Scene_GetIndexedModelResource(Shared_World *world, s32 type) {
#if __SIZEOF_POINTER__ > 4
    s32 *directory = GUEST_GET(world->indexedDirectory, s32 *);
#else
#line 83
    s32 *directory = world->indexedDirectory;
#endif
#line 84

    if (type < *directory) {
        return SetN64_GetDirectoryEntry(directory, world->indexedBank, type);
    }
    return 0;
}

s32 Scene_FindAlternateTriggerRange(char *world, u16 *triggerIds, s32 *firstIndex, s32 *lastIndex) {
    s32 groupFirst;
    s32 groupLast;
    s32 matchCount;
    s32 alternateRecordIndex;
    s32 alternateRecordCount;

#if __SIZEOF_POINTER__ > 4
    alternateRecordIndex = ((s32)GUEST_GET_WORD(((Shared_World *)world)->alternateRecordIndex));
    alternateRecordCount = ((Shared_World *)world)->alternateRecordCount;
    matchCount = Defs_FindSortedGroupRange(GUEST_PTR(alternateRecordIndex, u32 *), alternateRecordCount, *triggerIds,
        &groupFirst, &groupLast);
    if (matchCount != 0) {
        *firstIndex = ((s32)GUEST_GET_WORD(((Shared_World *)world)->alternateRecordArray)) + (groupFirst * 20);
#else
#line 98
    alternateRecordIndex = (s32)((Shared_World *)world)->alternateRecordIndex;
    alternateRecordCount = ((Shared_World *)world)->alternateRecordCount;
    matchCount = Defs_FindSortedGroupRange(GUEST_PTR(alternateRecordIndex, void *), alternateRecordCount, *triggerIds,
        &groupFirst, &groupLast);
    if (matchCount != 0) {
        *firstIndex = (s32)((Shared_World *)world)->alternateRecordArray + (groupFirst * 20);
#endif
#line 103
        matchCount = (groupLast - groupFirst) + 1;
        *lastIndex = matchCount;
    } else {
        *firstIndex = 0;
        *lastIndex = 0;
    }
    return matchCount;
}

void Scene_FindActorTriggerRange(char *world, void *levelActor, s32 *firstIndex, s32 *lastIndex) {
    s32 groupFirst;
    s32 last;
    s32 index;
    u32 first;
    s32 lastOffset;
    s32 sortedGroupRangeResult;
    s32 recordIndex;
    s32 recordCount;

    if (!(((LevelActor *)levelActor)->flags & 0x80000)) {
#if __SIZEOF_POINTER__ > 4
        first = ((u32)GUEST_GET_WORD(((Shared_World *)world)->actors));
        index = -1;
        if (GUEST_WORD(u32, levelActor) >= first) {
            lastOffset = ((Shared_World *)world)->actorCount * 744;
            lastOffset -= 744;
            if (first + lastOffset >= GUEST_WORD(u32, levelActor)) {
                index = (GUEST_WORD(u32, levelActor) - first) / 744;
#else
#line 123
        first = (u32)((Shared_World *)world)->actors;
        index = -1;
        if ((u32)levelActor >= first) {
            lastOffset = ((Shared_World *)world)->actorCount * 744;
            lastOffset -= 744;
            if (first + lastOffset >= (u32)levelActor) {
                index = ((u32)levelActor - first) / 744;
#endif
#line 130
            }
        }
    } else {
        index = -1;
    }
    if (index == -1) {
        *lastIndex = 0;
        return;
    }
#if __SIZEOF_POINTER__ > 4
    recordIndex = ((s32)GUEST_GET_WORD(((Shared_World *)world)->recordIndex));
    recordCount = ((Shared_World *)world)->recordCount;
    sortedGroupRangeResult = Defs_FindSortedGroupRange(GUEST_PTR(recordIndex, u32 *), recordCount, index,
        &groupFirst, &last);
    if (sortedGroupRangeResult != 0) {
        *firstIndex = ((s32)GUEST_GET_WORD(((Shared_World *)world)->recordArray)) + (groupFirst * 20);
#else
#line 139
    recordIndex = (s32)((Shared_World *)world)->recordIndex;
    recordCount = ((Shared_World *)world)->recordCount;
    sortedGroupRangeResult = Defs_FindSortedGroupRange(GUEST_PTR(recordIndex, void *), recordCount, index,
        &groupFirst, &last);
    if (sortedGroupRangeResult != 0) {
        *firstIndex = (s32)((Shared_World *)world)->recordArray + (groupFirst * 20);
#endif
#line 144
        *lastIndex = (last - groupFirst) + 1;
    } else {
        *firstIndex = 0;
        *lastIndex = 0;
    }
}

void Scene_ActivateTriggersOfKind(Shared_World *world, s32 triggerKind) {
    s32 primaryRemaining;
    s32 alternateRemaining;
    Record14 *trigger;
    Record14 *alternateTrigger;

    primaryRemaining = world->recordCount;
#if __SIZEOF_POINTER__ > 4
    trigger = GUEST_GET(world->recordArray, Record14 *);
#else
#line 158
    trigger = world->recordArray;
#endif
#line 159
    primaryRemaining -= 1;
    if (primaryRemaining != -1) {
        do {
            if (trigger->kind == triggerKind) {
                Link_ActivateTrigger(trigger);
            }
            primaryRemaining -= 1;
            trigger = trigger + 1;
        } while (primaryRemaining != -1);
    }
#if __SIZEOF_POINTER__ > 4
    alternateTrigger = GUEST_GET(world->alternateRecordArray, Record14 *);
#else
#line 169
    alternateTrigger = world->alternateRecordArray;
#endif
#line 170
    alternateRemaining = world->alternateRecordCount;
    alternateRemaining -= 1;
    if (alternateRemaining != -1) {
        do {
            if (alternateTrigger->kind == triggerKind) {
                Link_ActivateTrigger(alternateTrigger);
            }
            alternateRemaining -= 1;
            alternateTrigger = alternateTrigger + 1;
        } while (alternateRemaining != -1);
    }
}

s32 Scene_TestTriggerKindFlags(char *object, s32 type) {
    s32 index;
    Record14 *record;
    u8 *flags;

    index = ((Shared_World *)object)->recordCount;
#if __SIZEOF_POINTER__ > 4
    record = GUEST_GET(((Shared_World *)object)->recordArray, Record14 *);
#else
#line 189
    record = ((Shared_World *)object)->recordArray;
#endif
#line 190
    index--;
    if (index != -1) {
        flags = &record->flags;
        do {
            if (flags[1] == type &&
                (*flags & 0x40) == 0) {
                return 0;
            }
            index--;
            flags += sizeof(Record14);
        } while (index != -1);
    }

    index = ((Shared_World *)object)->alternateRecordCount;
#if __SIZEOF_POINTER__ > 4
    record = GUEST_GET(((Shared_World *)object)->alternateRecordArray, Record14 *);
#else
#line 204
    record = ((Shared_World *)object)->alternateRecordArray;
#endif
#line 205
    index--;
    if (index != -1) {
        do {
            if (record->kind == type &&
                (record->flags & 0x40) == 0) {
                return 0;
            }
            index--;
            record++;
        } while (index != -1);
    }

    return 1;
}
