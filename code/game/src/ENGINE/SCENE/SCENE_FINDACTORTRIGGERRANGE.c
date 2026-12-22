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
extern s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);

/* The callee takes both vectors as CVector3, in XMM registers. The Triples hold the same three words. */
extern void * SpawnModelEffect(void *, void *, s32, CVector3, CVector3, s32, f32);
#define SpawnModelEffect(a, b, c, rotation, position, owner, lifetime) \
    SpawnModelEffect(a, b, c, *(CVector3 *)&(rotation), *(CVector3 *)&(position), owner, lifetime)
#line 15


extern f32 Region_GetPolygonHeight(void *, f32, f32);

extern f32 Graphu64_GetTrianglePlaneHeight(void *node, f32 x, f32 z);

extern s32 GetDirectoryEntry(s32 *directory, s32 bankOffset, s32 level);

extern void Link_ActivateTrigger(void *trigger);

void Scene_SpawnUnrotatedEffect(s32 worldAddress, s32 ownerId, Triple position, s32 modelId, f32 lifetime) {
    Triple zero;

    zero.x = 0;
    zero.y = 0;
    zero.z = 0;
    SpawnModelEffect(&(((Shared_World *)(worldAddress)))->system11778, 0, modelId, zero, position, ownerId, lifetime);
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
    return ((void *)(Scene_FindFloorPolygon(&g_world, position)));
#line 55
}

/* Searches the counted pointer list at offset 0x1B620 of a world record for the first entry whose definition id at 0x18->0xC equals the given id, returning it or null. */







SceneDefinitionActorView *Scene_FindSwitchByDefinitionId(World *world, s32 id) {
    s32 i;
    SceneDefinitionActorView *found = 0;

    for (i = 0; i < world->count; i++) {
        if (((MenuActorInputView *)(((struct SceneDefinitionActorView *)(world->list[i]))->def))->input == id) {
#line 71
            found = ((SceneDefinitionActorView *)(world->list[i]));
#line 72
            break;
        }
    }
    return found;
}

void Scene_LocateTextureResource(void *world, s32 sectionIndex, s32 *resourceAddressOutput, s32 *sectionSizeOut) {
    Shared_World *scene = world;
    *resourceAddressOutput = LocatePackSection(scene->textureDirectory, scene->textureBank, sectionIndex, sectionSizeOut);
#line 80
}

s32 Scene_GetIndexedModelResource(Shared_World *world, s32 type) {
    s32 *directory = ((s32 *)(world->indexedDirectory));
#line 84

    if (type < *directory) {
        return GetDirectoryEntry(directory, world->indexedBank, type);
    }
    return 0;
}

s32 Scene_FindIndexedModelObject(const Shared_World *world, s32 resourceKey) {
    s32 *directory = ((s32 *)(world->indexedDirectory));
    s32 count;
    s32 i;
    if (!directory) {
        return -1;
    }
    count = *directory;
    for (i = 0; i < count; ++i) {
        if (GetDirectoryEntry(directory, world->indexedBank, i) == resourceKey) {
            return i;
        }
    }
    return -1;
}

s32 Scene_FindAlternateTriggerRange(char *world, u16 *triggerIds, uintptr_t *firstIndex, s32 *lastIndex) {
    s32 groupFirst;
    s32 groupLast;
    s32 matchCount;
    uintptr_t alternateRecordIndex;
    s32 alternateRecordCount;

    alternateRecordIndex = ((uintptr_t)((Shared_World *)world)->alternateRecordIndex);
    alternateRecordCount = ((Shared_World *)world)->alternateRecordCount;
    matchCount = Defs_FindSortedGroupRange(((u32 *)(alternateRecordIndex)), alternateRecordCount, *triggerIds,
        &groupFirst, &groupLast);
    if (matchCount != 0) {
        *firstIndex = ((uintptr_t)((Shared_World *)world)->alternateRecordArray) + (groupFirst * sizeof(Record14));
#line 103
        matchCount = (groupLast - groupFirst) + 1;
        *lastIndex = matchCount;
    } else {
        *firstIndex = 0;
        *lastIndex = 0;
    }
    return matchCount;
}

void Scene_FindActorTriggerRange(char *world, void *levelActor, uintptr_t *firstIndex, s32 *lastIndex) {
    s32 groupFirst;
    s32 last;
    s32 index;
    uintptr_t first;
    s32 lastOffset;
    s32 sortedGroupRangeResult;
    uintptr_t recordIndex;
    s32 recordCount;

    if (!(((LevelActor *)levelActor)->flags & 0x80000)) {
        first = ((uintptr_t)((Shared_World *)world)->actors);
        index = -1;
        if (((uintptr_t)(levelActor)) >= first) {
            lastOffset = ((Shared_World *)world)->actorCount * sizeof(LevelActor);
            lastOffset -= sizeof(LevelActor);
            if (first + lastOffset >= ((uintptr_t)(levelActor))) {
                index = (((uintptr_t)(levelActor)) - first) / sizeof(LevelActor);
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
    recordIndex = ((uintptr_t)((Shared_World *)world)->recordIndex);
    recordCount = ((Shared_World *)world)->recordCount;
    sortedGroupRangeResult = Defs_FindSortedGroupRange(((u32 *)(recordIndex)), recordCount, index,
        &groupFirst, &last);
    if (sortedGroupRangeResult != 0) {
        *firstIndex = ((uintptr_t)((Shared_World *)world)->recordArray) + (groupFirst * sizeof(Record14));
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
    trigger = ((Record14 *)(world->recordArray));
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
    alternateTrigger = ((Record14 *)(world->alternateRecordArray));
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
    record = ((Record14 *)(((Shared_World *)object)->recordArray));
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
    record = ((Record14 *)(((Shared_World *)object)->alternateRecordArray));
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
