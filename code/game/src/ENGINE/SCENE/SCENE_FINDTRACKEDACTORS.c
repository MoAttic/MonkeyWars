#include "PORT/STORAGE_VIEW.H"
#include "COMMON/HOST_LIBC.H"
#include "include_asm.h"
#include "COMMON/WORLDRECAT1B6A4.H"
#include "COMMON/MEASUREDRECAT14V4.H"
#include "COMMON/MEASUREDRECAT14V2.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/MANAGER.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/SCENERECAT10C0.H"
#include "COMMON/COLORENTRY.H"
#include "ENGINE/SCENE_SETLEVELACTORSTATEBIT.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SCENE/SCENE_FINDTRACKEDACTORS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SYSTEM/DEFS.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLDSORTENTRY.H"

/* SCENE_14.CPP */

extern s32 GetDirectoryEntry(s32 *directory, s32 bankOffset, s32 level);

extern void *Cache_RequestWordCountedResourcePinned(s32 cacheAddress, void **handle, s32 resourceKey, void *loadTag);

extern void **Cache_RequestPackSection(s32 cacheAddress, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag);



extern void Scene_ReleaseCachedLevelData(Shared_World *world);

extern s32 LocatePackSection(void *, s32, s32, s32 *);


extern void CResource_UnpackRequest();


extern void Cache_UnlockResource(void *cacheContext, void *resource);

s32 CollectVisibleEffectNodes(void *, void *);

/* Advances the fractional animation clock and updates every active object with the resulting tick flag. */

extern void Statinst_DispatchAttachmentEvents(void *, s32);

/* Releases the resource of each of the owner's listed entries through Cache_UnlockResource, then clears the counters at 0x944, 0xC4C and 0x10BC, and moves the entry count to 0x1500 and zeroes it. */

void *Scene_GetPlatformRoutePoint(void *a, s32 b, s32 c) {
    void *r1;
    ResidentDataChunk *r2;
    s32 field;

    r1 = GetPackSection(((void *)(((Shared_World *)a)->routeCount)), b);
#line 57
    r2 = GetPackSection(r1, 1);
    field = r2->width;
    return r2->data + (c * field);
}

s32 Scene_FindNearestRouteFrame(void *worldPointer, s32 routeIndex, void *queryPosition) {
    CVector3 position;
    AnimationPoseFrameSet *list;
    Shared_World *world = worldPointer;
    AnimationPoseFrame *item;
    f32 distSq;
    f32 bestDist;
    f32 bestIndex;
    s32 count;
    s32 index;

    bestIndex = g_nearestRouteFrameAbsentIndex;
    bestDist = 0.0f;
    index = 0;
    list = GetPackSection(GetPackSection(((void *)(world->routeCount)), routeIndex), 1);
#line 77
    count = list->count;
    item = list->frames;
    if (count > 0) {
        do {
            Graphu64_SubtractVectors(&position, queryPosition, item);
            distSq = (position.x * position.x) +
                     (position.y * position.y) +
                     (position.z * position.z);
            if ((bestIndex < 0.0f) || (distSq < bestDist)) {
                bestIndex = (f32)index;
                bestDist = distSq;
            }
            index += 1;
            item++;
        } while (index < count);
    }
    return (s32)bestIndex;
}

void Scene_CopyLevelName(Shared_World *world, s32 type, void *levelName, s32 maximumBytes) {
    void *specialTable;
    s32 resourceKey;
    void *levelIndexHandle;
    CachedResource *node;
    s32 count;

    resourceKey = GetDirectoryEntry(((s32 *)(world->resourceDirectory)), world->resourceBank, type);
#line 104
    levelIndexHandle = Cache_RequestWordCountedResourcePinned(0, &specialTable, resourceKey, g_levelIndexText);
    node = (CachedResource *)Cache_RequestPackSection(0, specialTable, 8, resourceKey, world, 0, &g_sceneLevelNameRequestTagDe + 4);
#line 106
    count = node->dataSize;
    if (maximumBytes < count) {
        count = maximumBytes;
    }
    native_copy_bytes(levelName, ((const void *)(node->data)), count);
#line 111
    Cache_ReleaseResource(0, node);
#line 112
    if (world->level != type) {
        Cache_ReleaseResource(0, ((void *)(levelIndexHandle)));
#line 114
    }
}

void *Scene_GetBlLevelData(void *world, s32 record) {
    s32 sectionSize;
    void **resource;
    s32 key;
    s32 size;
    s32 one;

    if (((struct RegionFreeBlockSizeView *)(world))->value == 0 || ((struct WorldTrackedRecordView *)(world))->value != record) {
        Scene_ReleaseCachedLevelData(world);
        if (((struct WorldResourceKeyView *)(world))->value != 0) {
            size = 16;
            one = 1;
            resource = Cache_RequestResource(0, ((struct WorldResourceKeyView *)(world))->value,
                                     ((struct WorldResourceKeyView *)(world))->value,
                                     ((struct RegionAllocatedBlockSizeView *)(world))->value, size, 0, 0,
                                     g_sceneResourceRequestSpareDe, one);
            if (resource != 0) {
                key = LocatePackSection(((void *)(((uintptr_t)(*(void **)resource)))), ((struct WorldResourceKeyView *)(world))->value,
#line 135
                                    record, &sectionSize);
                Cache_ReleaseResource(0, resource);
                if (((((struct WorldResourceHandleView *)(world))->value) = (Cache_RequestResource(0, key, key, sectionSize, size, 0,
                                   &CResource_UnpackRequest, g_sceneUnpackRequestSpare, one))) != 0) {
                    ((struct WorldTrackedRecordView *)(world))->value = record;
#line 141
                } else {
                    return 0;
                }
            }
        }
    }
    if (((uintptr_t)(((struct WorldResourceHandleView *)(world))->value))!= 0) {
#line 148
        return ((void *)(*((void **)(((struct SceneLevelNameView *)(world))->value))));
#line 149
    }
    return 0;
}

void Scene_ReleaseCachedGeometry(void *world) {
    Shared_World *scene = world;
    if (scene->geometryHandle) {
        void **list = GetPackSection(scene->geometryCache, 0);
        for (; *list; ++list) Cache_UnlockResource(0, *list);
        Cache_ReleaseResource(0, scene->geometryHandle);
        scene->geometryHandle = NULL;
        scene->geometryCache = NULL;
        scene->geometryReplay[0] = scene->geometryReplay[1] = 0;
    }
}

void Scene_CollectVisibleEffects(void *results) {
    CollectVisibleEffectNodes(&((Shared_World *)results)->system11778, results);
}

/** Clear the object field at offset 0x10BC. */
void Scene_ClearTransparentInstanceCount(void *object) {
    SceneActiveResourceCountView *record = object;
    record->activeResourceCount = 0;
}

/** Clear the scene counters and linked state fields. */
void Scene_ClearSceneObjectCounts(void *object) {
    ((Shared_World *)object)->interactiveCount = 0;
    ((Shared_World *)object)->moverCount = 0;
    ((Shared_World *)object)->queuedCount = 0;
    ((Shared_World *)object)->registeredCount = 0;
    ((Shared_World *)object)->kind1Count = 0;
    ((Shared_World *)object)->flaggedCount = 0;
    ((Shared_World *)object)->kind5Count = 0;
    ((Shared_World *)object)->model64FCount = 0;
    ((Shared_World *)object)->model64DCount = 0;
    ((Shared_World *)object)->drawableCount = 0;
    ((Shared_World *)object)->sectorCount = 0;
}

extern float g_frameElapsedTime;

/* The phase advances by the frame's elapsed time (g_frameElapsedTime, 0x800D2988, a variable the frame timing sets:
 * 0.5 at boot), not by a constant 1.0 (ROM 0x8028D67C: lwc1 0x2988 from 0x800D0000, then add.s). */
void Scene_UpdateStaticEventInstances(StateSceneUpdateStaticEventInstances *scene)
{
  f32 nextEventPhase;
  s32 object;
  int first_index;
  s32 instanceIndex;
  s32 dispatchAll;

  nextEventPhase = scene->eventPhase + g_frameElapsedTime;
  scene->eventPhase = nextEventPhase;
  dispatchAll = 1;
  if (!(nextEventPhase > 0.0f))
  {
    dispatchAll = 0;
  }
  if (dispatchAll != 0)
  {
    scene->eventPhase = (f32) (nextEventPhase - ((f32) (((s32) nextEventPhase) + 1)));
  }
  instanceIndex = (first_index = 0);
  if (scene->trackedInstanceCount > first_index)
  {
    do
    {
      object = scene->values[instanceIndex];
      Statinst_DispatchAttachmentEvents(((void *)(object)), dispatchAll);
      instanceIndex += 1;
    }
    while (instanceIndex < scene->trackedInstanceCount);
  }
}

s32 Scene_GetLevelActorIndex(void *container, void *actorStorage) {
    Container *scene = container;
    LevelActor *actor = actorStorage;
    void *base;

    if (actor->flags & 0x80000) {
        return -1;
    }
    base = ((void *)(scene->actors));
#line 243
    if (actorStorage >= base &&
        (char *)actorStorage <= (char *)base + ((u32)scene->actorCount * sizeof(LevelActor) - sizeof(LevelActor))) {
        return (((u32)(actorStorage)) - ((u32)(base))) / 744;
#line 246
    }
    return -1;
}

void Scene_FindSelectedTriggerRange(char *world, s32 useAlternateRecords, s32 group, s32 *recordsOutput, s32 *countOutput) {
    s32 firstRecordIndex;
    s32 lastRecordIndex;
    s32 recordIndex;
    s32 recordCount;
    s32 offset;

    if (useAlternateRecords != 0) {
        recordIndex = ((s32)((uintptr_t)(((Shared_World *)world)->alternateRecordIndex)));
        recordCount = ((Shared_World *)world)->alternateRecordCount;
    } else {
        recordIndex = ((s32)((uintptr_t)(((Shared_World *)world)->recordIndex)));
#line 262
        recordCount = ((Shared_World *)world)->recordCount;
    }
    if (Defs_FindSortedGroupRange(((u32 *)(recordIndex)), recordCount, group, &firstRecordIndex, &lastRecordIndex) != 0) {
#line 265
        offset = firstRecordIndex * 20;
        if (useAlternateRecords != 0) {
            *recordsOutput = ((s32)((uintptr_t)(((Shared_World *)world)->alternateRecordArray))) + offset;
        } else {
            *recordsOutput = ((s32)((uintptr_t)(((Shared_World *)world)->recordArray))) + offset;
#line 270
        }
        *countOutput = (lastRecordIndex - firstRecordIndex) + 1;
    } else {
        *recordsOutput = 0;
        *countOutput = 0;
    }
}

void Scene_UnlockActiveSectionResources(void *world) {
    Shared_World *scene = world;
    for (s32 i = 0; i < scene->sectorCount; ++i)
        Cache_UnlockResource(0, scene->sectors[i].resource);
    scene->interactiveCount = 0;
    scene->queuedCount = 0;
    scene->drawableCount = 0;
    scene->sectorEntryCount = scene->sectorCount;
    scene->sectorCount = 0;
}

void Scene_ResetTransitionViewport(void) {
    s32 viewportWidth;
    s32 viewportHeight;

    Cinema_SetLoopMode(0);
    Cinema_SetResponse(g_sceneTransitionCinemaResponseDe);
    viewportWidth = 480;
    if (g_frontendCurrentVideoModeIndex == 0) {
        viewportWidth = 380;
        viewportHeight = 220;
    } else {
        viewportHeight = 360;
    }
    Cinema_SetViewport(viewportWidth, viewportHeight, 0, 0);
}

void Scene_CacheBlLevelData(void *world, s32 sectionIndex) {
    s32 sectionSize;
    void **resource;
    s32 key;
    s32 size;
    s32 one;

    if (((struct RegionFreeBlockSizeView *)(world))->value == 0 || ((struct WorldTrackedRecordView *)(world))->value != sectionIndex) {
        Scene_ReleaseCachedLevelData(world);
        if (((struct WorldResourceKeyView *)(world))->value != 0) {
            size = 16;
            one = 1;
            resource = Cache_RequestResource(0, ((struct WorldResourceKeyView *)(world))->value,
                                     ((struct WorldResourceKeyView *)(world))->value,
                                     ((struct RegionAllocatedBlockSizeView *)(world))->value, size, 0, 0,
                                     g_sceneResourceRequestSpareDe, one);
            if (resource != 0) {
                key = LocatePackSection(((void *)(((uintptr_t)(*(void **)resource)))), ((struct WorldResourceKeyView *)(world))->value,
#line 331
                                    sectionIndex, &sectionSize);
                Cache_ReleaseResource(0, resource);
                if (((((struct WorldResourceHandleView *)(world))->value) = (Cache_RequestResource(0, key, key, sectionSize, size, 0,
                                   &CResource_UnpackRequest, g_sceneUnpackRequestSpare, one))) != 0) {
                    ((struct WorldTrackedRecordView *)(world))->value = sectionIndex;
#line 337
                }
            }
        }
    }
}

#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_EU_X) || defined(VERSION_US)
float k_SceneFindtrackedactorsEncodedWords[3] = {
    1.0f, 1.0f, 1.0f,
};
#endif

/* 8028B64C_9.CPP */
extern s32 GetPackSectionSize(s32 *table, s32 index);

void Scene_ReleaseCachedLevelData(Shared_World *world) {
    void *handle;

    handle = ((void *)(world->resourceHandle));
#line 356
    if (handle != 0) {
        Cache_ReleaseResource(0, handle);
        ((world->resourceHandle) = (void *)(0));
#line 359
        world->resourceKey = -1;
    }
}

void Scene_AccessLevelStateSection(struct WorldSceneDispatchEnabledEntityTrigger *world, s32 usePrimaryLevels, s32 index, s32 levelIndex) {
    void *base;
    void *table;

    if (usePrimaryLevels != 0) {
        base = ((void *)(world->levels));
#line 369
    } else {
        base = ((void *)(world->secondaryLevels));
#line 371
    }
    table = GetPackSection(GetPackSection(GetPackSection(base, 0), levelIndex), index);
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    GetPackSection(table, 1);
}

void Scene_SetSelectedLevelStateBit(struct WorldSceneDispatchEnabledEntityTrigger *world, s32 usePrimaryLevels, s32 index, s32 levelIndex, s32 bitIndex, s32 enabled) {
    void *base;
    void *table;
    u8 *base1;
    u8 *base2;
    s32 mask;
    s32 idx;
    s32 idx2;

    if (usePrimaryLevels != 0) {
        base = ((void *)(world->levels));
#line 389
    } else {
        base = ((void *)(world->secondaryLevels));
#line 391
    }
    table = GetPackSection(GetPackSection(GetPackSection(base, 0), levelIndex), index);
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    base1 = (u8 *) GetPackSection(table, 1);
    base2 = base1;
    mask = 1 << (bitIndex & 7);
    if (enabled != 0) {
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

s32 Scene_TestSelectedLevelStateBit(struct WorldSceneDispatchEnabledEntityTrigger *world, s32 usePrimaryLevels, s32 index, s32 levelIndex, s32 bitIndex) {
    void *base;
    void *table;
    u8 *stateBits;
    s32 mask;
    s32 i;

    if (usePrimaryLevels != 0) {
        base = ((void *)(world->levels));
#line 422
    } else {
        base = ((void *)(world->secondaryLevels));
#line 424
    }
    table = GetPackSection(GetPackSection(GetPackSection(base, 0), levelIndex), index);
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    stateBits = (u8 *)GetPackSection(table, 1);
    mask = 1 << (bitIndex & 7);
    i = bitIndex;
    if (i < 0) {
        i += 7;
    }
    return (stateBits[i >> 3] & mask) != 0;
}

s32 Scene_TestSecondaryLevelBit(void *worldStorage, s32 index, s32 bitIndex) {
    Shared_World *world = worldStorage;
    void *table;
    u8 *stateBits;
    s32 mask;
    s32 i;

    table = GetPackSection(GetPackSection(GetPackSection(((void *)(world->secondaryLevels)), 0), index), 0);
#line 445
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    stateBits = (u8 *)GetPackSection(table, 1);
    mask = 1 << (bitIndex & 7);
    i = bitIndex;
    if (i < 0) {
        i += 7;
    }
    return (stateBits[i >> 3] & mask) != 0;
}

s32 Scene_TestActorBitForLevel(Field_void_80 *world, s32 index, s32 actorIndex) {
    void *table;
    u8 *stateBits;
    s32 mask;
    s32 i;

    table = GetPackSection(GetPackSection(GetPackSection(((void *)(world->value)), 0), index), 0);
#line 463
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    stateBits = (u8 *)GetPackSection(table, 1);
    mask = 1 << (actorIndex & 7);
    i = actorIndex;
    if (i < 0) {
        i += 7;
    }
    return (stateBits[i >> 3] & mask) != 0;
}

s32 Scene_TestRecordBitForLevel(Field_void_80 *world, s32 index, s32 recordIndex) {
    void *table;
    u8 *stateBits;
    s32 mask;
    s32 i;

    table = GetPackSection(GetPackSection(GetPackSection(((void *)(world->value)), 0), index), 1);
#line 481
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    stateBits = (u8 *)GetPackSection(table, 1);
    mask = 1 << (recordIndex & 7);
    i = recordIndex;
    if (i < 0) {
        i += 7;
    }
    return (stateBits[i >> 3] & mask) != 0;
}

s32 Scene_TestTriggerBitForLevel(Field_void_80 *world, s32 index, s32 triggerIndex) {
    void *table;
    u8 *stateBits;
    s32 mask;
    s32 i;

    table = GetPackSection(GetPackSection(GetPackSection(((void *)(world->value)), 0), index), 2);
#line 499
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    stateBits = (u8 *)GetPackSection(table, 1);
    mask = 1 << (triggerIndex & 7);
    i = triggerIndex;
    if (i < 0) {
        i += 7;
    }
    return (stateBits[i >> 3] & mask) != 0;
}

/* world_actorscan.CPP */
u8 *Scene_GetTriggerCounterAddress(Shared_World *world, s32 triggerIndex) {
    void *packSectionResult;
    packSectionResult = GetPackSection(((void *)(world->bitSections)), 1);
#line 514
    GetPackSection(packSectionResult, 0);
    return (u8 *)GetPackSection(packSectionResult, 1) + triggerIndex;
#line 516
}

void Scene_SwapDistanceSortEntries(void *leftEntry, void *rightEntry) {
    WorldSortEntry *left = leftEntry;
    WorldSortEntry *right = rightEntry;
    WorldSortEntry tmp;

    tmp = *left;
    *left = *right;
    *right = tmp;
}

s32 Scene_CompareDistanceAscending(WorldSortEntry *left, WorldSortEntry *right) {
    s32 result;
    result = 1;
    if ((left->distance) < (right->distance)) {
        result = -1;
    }
    return result;
}

s32 Scene_CompareDistanceDescending(void *leftEntry, void *rightEntry)
{
  WorldSortEntry *left = leftEntry;
  WorldSortEntry *right = rightEntry;
  f32 leftDistance;
  s32 sortOrder;
  leftDistance = left->distance;
  sortOrder = 1;
  if ((right->distance) < leftDistance)
  {
    sortOrder = -1;
  }
  return sortOrder;
}

void Scene_CollectTypeFourteenActors(Shared_World *world) {
    s32 found;
    s32 clear_index;
    LevelActor *record;
    struct Shared_Pickup **clear_ptr;
    struct Shared_Pickup **out;
    s32 wanted_type;

    found = 0;
    clear_index = 15;
    record = ((LevelActor *)(world->actors));
#line 559
    world->specialActorCount = 0;
    do {
        ((world->specialActors[clear_index]) = (void *)(0));
#line 562
        clear_index--;
    } while (clear_index >= 0);

    if (world->actorCount > 0) {
        clear_index = 0;
        wanted_type = 14;
        do {
            if ((((struct Def *)(record->definition)))->type == wanted_type) {
#line 570
                ((world->specialActors[found]) = (record));
#line 571
                found++;
            }
            if (found >= 16) {
                break;
            }
            clear_index++;
            if (clear_index >= world->actorCount) {
                break;
            }
            record++;
        } while (1);
    }
    world->specialActorCount = found;
}

extern void *g_sceneTrackedActors[4];
extern void *g_fragTagObjectiveActor;
extern s32 Scene_GetModelIdAtIndex(Shared_World *world, s32 id);
void Scene_FindTrackedActors(Shared_World *world) {
    LevelActor *actor = ((LevelActor *)(world->actors));
#line 591
    s32 i;
    ((g_fragTagObjectiveActor) = (0));
    for (i = 0; i < 4; i++) {
        ((g_sceneTrackedActors[i]) = (0));
    }
    for (i = 0; i < world->actorCount; actor++, i++) {
        struct Def *def = ((struct Def *)(actor->definition));
#line 598
        if (def->type == 3) {
            if (Scene_GetModelIdAtIndex(&g_world, def->id) == 3031) {
                ((g_fragTagObjectiveActor) = (actor));
                return;
            }
        } else if (def->type == 10) {
            switch (actor->type) {
            case 1619:
                ((g_sceneTrackedActors[0]) = (actor));
                break;
            case 1620:
                ((g_sceneTrackedActors[1]) = (actor));
                break;
            case 1621:
                ((g_sceneTrackedActors[2]) = (actor));
                break;
            case 1622:
                ((g_sceneTrackedActors[3]) = (actor));
                break;
            }
        }
    }
}
