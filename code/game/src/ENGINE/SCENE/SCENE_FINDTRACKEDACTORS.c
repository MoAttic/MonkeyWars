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
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "COMMON/CACHE_RELEASERESOURCE.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLDSORTENTRY.H"

/* SCENE_14.CPP */

extern s32 SetN64_GetDirectoryEntry(s32 *directory, s32 bankOffset, s32 level);

#if __SIZEOF_POINTER__ > 4
extern s32 Cache_RequestWordCountedResourcePinned(s32 cacheAddress, void **handle, s32 resourceKey, void *loadTag);

extern void **Cache_RequestPackSection(s32 cacheAddress, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag);
#else
#line 29
extern s32 Cache_RequestWordCountedResourcePinned(s32 cacheAddress, s32 *handle, s32 resourceKey, void *loadTag);

extern void **Cache_RequestPackSection(s32 cacheAddress, void *handle, s32 sectionSelector, s32 resourceKey, void *world, void *resourceTag, void *loadTag);
#endif



extern void Scene_ReleaseCachedLevelData(Shared_World *world);

extern s32 SetN64_LocatePackSection(void *, s32, s32, s32 *);

#undef g_cResource_UnpackRequestEntry
extern unsigned char g_cResource_UnpackRequestEntry[];
#define g_cResource_UnpackRequestEntry STORAGE_VIEW(g_cResource_UnpackRequestEntry, s32)

extern void Cache_UnlockResource(void *cacheContext, void *resource);

s32 SetN64_CollectVisibleEffectNodes(void *, void *);

/* Advances the fractional animation clock and updates every active object with the resulting tick flag. */

extern void Statinst_DispatchAttachmentEvents(void *, s32);

/* Releases the resource of each of the owner's listed entries through Cache_UnlockResource, then clears the counters at 0x944, 0xC4C and 0x10BC, and moves the entry count to 0x1500 and zeroes it. */

void *Scene_GetPlatformRoutePoint(void *a, s32 b, s32 c) {
    void *r1;
    ResidentDataChunk *r2;
    s32 field;

#if __SIZEOF_POINTER__ > 4
    r1 = SetN64_GetPackSection(GUEST_GET(((Shared_World *)a)->routeCount, void *), b);
#else
#line 56
    r1 = SetN64_GetPackSection(((Shared_World *)a)->routeCount, b);
#endif
#line 57
    r2 = SetN64_GetPackSection(r1, 1);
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
#if __SIZEOF_POINTER__ > 4
    list = SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(world->routeCount, void *), routeIndex), 1);
#else
#line 76
    list = SetN64_GetPackSection(SetN64_GetPackSection(world->routeCount, routeIndex), 1);
#endif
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
#if __SIZEOF_POINTER__ > 4
    void *specialTable;
#else
#line 98
    s32 specialTable;
#endif
    s32 resourceKey;
    s32 levelIndexHandle;
    CachedResource *node;
    s32 count;

#if __SIZEOF_POINTER__ > 4
    resourceKey = SetN64_GetDirectoryEntry(GUEST_GET(world->resourceDirectory, s32 *), world->resourceBank, type);
#else
#line 103
    resourceKey = SetN64_GetDirectoryEntry(world->resourceDirectory, world->resourceBank, type);
#endif
#line 104
    levelIndexHandle = Cache_RequestWordCountedResourcePinned(0, &specialTable, resourceKey, g_levelIndexText);
#if __SIZEOF_POINTER__ > 4
    node = (CachedResource *)Cache_RequestPackSection(0, specialTable, 8, resourceKey, world, 0, &g_sceneLevelNameRequestTagDe + 4);
#else
#line 105
    node = Cache_RequestPackSection(0, GUEST_PTR(specialTable, void *), 8, resourceKey, GUEST_PTR(world, void *), 0, &g_sceneLevelNameRequestTagDe + 4);
#endif
#line 106
    count = node->dataSize;
    if (maximumBytes < count) {
        count = maximumBytes;
    }
#if __SIZEOF_POINTER__ > 4
    Libc_CopyBytes(levelName, GUEST_GET(node->data, const void *), count);
#else
#line 110
    Libc_CopyBytes(levelName, node->data, count);
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
    Cache_ReleaseResource(0, GUEST_PTR(GUEST_WORD(s32, node), void *));
#else
#line 111
    Cache_ReleaseResource(0, GUEST_PTR(node, void *));
#endif
#line 112
    if (world->level != type) {
        Cache_ReleaseResource(0, GUEST_PTR(levelIndexHandle, void *));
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
#if __SIZEOF_POINTER__ > 4
                key = SetN64_LocatePackSection(GUEST_PTR(GUEST_GET_WORD(*(N64cGuestPtr *)resource), void *), ((struct WorldResourceKeyView *)(world))->value,
#else
#line 134
                key = SetN64_LocatePackSection(GUEST_PTR(*resource, void *), ((struct WorldResourceKeyView *)(world))->value,
#endif
#line 135
                                    record, &sectionSize);
                Cache_ReleaseResource(0, resource);
#if __SIZEOF_POINTER__ > 4
                if (GUEST_SET(((struct WorldResourceHandleView *)(world))->value,
                     Cache_RequestResource(0, key, key, sectionSize, size, 0,
                                   &g_cResource_UnpackRequestEntry, g_sceneUnpackRequestSpare, one)) != 0) {
                    ((struct WorldTrackedRecordView *)(world))->value = record;
#else
#line 137
                if ((((struct WorldResourceHandleView *)(world))->value =
                     Cache_RequestResource(0, key, key, sectionSize, size, 0,
                                   &g_cResource_UnpackRequestEntry, g_sceneUnpackRequestSpare, one)) != 0) {
                    ((struct WorldTrackedRecordView *)(world))->value = record;
#endif
#line 141
                } else {
                    return 0;
                }
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(((struct WorldResourceHandleView *)(world))->value)!= 0) {
#else
#line 147
    if (((struct WorldResourceHandleView *)(world))->value != 0) {
#endif
#line 148
#if __SIZEOF_POINTER__ > 4
        return GUEST_GET(*GUEST_GET(((struct SceneLevelNameView *)(world))->value, N64cGuestPtr *), void *);
#else
#line 148
        return *((struct SceneLevelNameView *)(world))->value;
#endif
#line 149
    }
    return 0;
}

void Scene_ReleaseCachedGeometry(void *world) {
    SceneSceneDrawCachedOpaqueGeometry *object = world;
    s32 *list;
    s32 val;

    if (object->loaded != 0) {
#if __SIZEOF_POINTER__ > 4
        list = (s32 *) SetN64_GetPackSection(GUEST_GET(object->model, void *), 0);
#else
#line 159
        list = (s32 *) SetN64_GetPackSection(object->model, 0);
#endif
#line 160
        if (*list != 0) {
            do {
                val = *list;
                list += 1;
                Cache_UnlockResource(0, GUEST_PTR(val, void *));
            } while (*list != 0);
        }
        Cache_ReleaseResource(0, GUEST_PTR(object->loaded, void *));
#line 168
        object->loaded = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(object->model, 0);
#else
#line 169
        object->model = 0;
#endif
#line 170
    }
}

void Scene_CollectVisibleEffects(s32 results) {
    SetN64_CollectVisibleEffectNodes(GUEST_PTR(results + 0x11778, void *), GUEST_PTR(results, void *));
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
      Statinst_DispatchAttachmentEvents(GUEST_PTR(object, void *), dispatchAll);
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
#if __SIZEOF_POINTER__ > 4
    base = GUEST_GET(scene->actors, void *);
#else
#line 242
    base = scene->actors;
#endif
#line 243
    if (actorStorage >= base &&
        (char *)actorStorage <= (char *)base + ((u32)scene->actorCount * sizeof(LevelActor) - sizeof(LevelActor))) {
#if __SIZEOF_POINTER__ > 4
        return (GUEST_WORD(u32, actorStorage) - GUEST_WORD(u32, base)) / 744;
#else
#line 245
        return ((u32)actorStorage - (u32)base) / 744;
#endif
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
#if __SIZEOF_POINTER__ > 4
        recordIndex = ((s32)GUEST_GET_WORD(((Shared_World *)world)->alternateRecordIndex));
        recordCount = ((Shared_World *)world)->alternateRecordCount;
    } else {
        recordIndex = ((s32)GUEST_GET_WORD(((Shared_World *)world)->recordIndex));
#else
#line 258
        recordIndex = (s32)((Shared_World *)world)->alternateRecordIndex;
        recordCount = ((Shared_World *)world)->alternateRecordCount;
    } else {
        recordIndex = (s32)((Shared_World *)world)->recordIndex;
#endif
#line 262
        recordCount = ((Shared_World *)world)->recordCount;
    }
#if __SIZEOF_POINTER__ > 4
    if (Defs_FindSortedGroupRange(GUEST_PTR(recordIndex, u32 *), recordCount, group, &firstRecordIndex, &lastRecordIndex) != 0) {
#else
#line 264
    if (Defs_FindSortedGroupRange(GUEST_PTR(recordIndex, void *), recordCount, group, &firstRecordIndex, &lastRecordIndex) != 0) {
#endif
#line 265
        offset = firstRecordIndex * 20;
        if (useAlternateRecords != 0) {
#if __SIZEOF_POINTER__ > 4
            *recordsOutput = ((s32)GUEST_GET_WORD(((Shared_World *)world)->alternateRecordArray)) + offset;
        } else {
            *recordsOutput = ((s32)GUEST_GET_WORD(((Shared_World *)world)->recordArray)) + offset;
#else
#line 267
            *recordsOutput = (s32)((Shared_World *)world)->alternateRecordArray + offset;
        } else {
            *recordsOutput = (s32)((Shared_World *)world)->recordArray + offset;
#endif
#line 270
        }
        *countOutput = (lastRecordIndex - firstRecordIndex) + 1;
    } else {
        *recordsOutput = 0;
        *countOutput = 0;
    }
}

void Scene_UnlockActiveSectionResources(OwnerSceneUnlockActiveSectionResources *owner) {
    s32 i;
    s32 n;
    s32 count;
    Triple *entries;

    n = owner->count;
    entries = owner->entries;
    for (i = 0; i < n; i++) {
        Cache_UnlockResource(0, GUEST_PTR(entries[i].x, void *));
    }
    count = owner->count;
    owner->reservedWord944 = 0;
    owner->reservedWordC4C = 0;
    owner->activeResourceCount = 0;
    owner->count = 0;
    owner->prevCount = count;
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
#if __SIZEOF_POINTER__ > 4
                key = SetN64_LocatePackSection(GUEST_PTR(GUEST_GET_WORD(*(N64cGuestPtr *)resource), void *), ((struct WorldResourceKeyView *)(world))->value,
#else
#line 330
                key = SetN64_LocatePackSection(GUEST_PTR(*resource, void *), ((struct WorldResourceKeyView *)(world))->value,
#endif
#line 331
                                    sectionIndex, &sectionSize);
                Cache_ReleaseResource(0, resource);
#if __SIZEOF_POINTER__ > 4
                if (GUEST_SET(((struct WorldResourceHandleView *)(world))->value,
                     Cache_RequestResource(0, key, key, sectionSize, size, 0,
                                   &g_cResource_UnpackRequestEntry, g_sceneUnpackRequestSpare, one)) != 0) {
                    ((struct WorldTrackedRecordView *)(world))->value = sectionIndex;
#else
#line 333
                if ((((struct WorldResourceHandleView *)(world))->value =
                     Cache_RequestResource(0, key, key, sectionSize, size, 0,
                                   &g_cResource_UnpackRequestEntry, g_sceneUnpackRequestSpare, one)) != 0) {
                    ((struct WorldTrackedRecordView *)(world))->value = sectionIndex;
#endif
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
extern s32 SetN64_GetPackSectionSize(s32 *table, s32 index);

void Scene_ReleaseCachedLevelData(Shared_World *world) {
    void *handle;

#if __SIZEOF_POINTER__ > 4
    handle = GUEST_GET(world->resourceHandle, void *);
#else
#line 355
    handle = world->resourceHandle;
#endif
#line 356
    if (handle != 0) {
        Cache_ReleaseResource(0, handle);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(world->resourceHandle, 0);
#else
#line 358
        world->resourceHandle = 0;
#endif
#line 359
        world->resourceKey = -1;
    }
}

void Scene_AccessLevelStateSection(struct WorldSceneDispatchEnabledEntityTrigger *world, s32 usePrimaryLevels, s32 index, s32 levelIndex) {
    void *base;
    void *table;

    if (usePrimaryLevels != 0) {
#if __SIZEOF_POINTER__ > 4
        base = GUEST_GET(world->levels, void *);
#else
#line 368
        base = world->levels;
#endif
#line 369
    } else {
#if __SIZEOF_POINTER__ > 4
        base = GUEST_GET(world->secondaryLevels, void *);
#else
#line 370
        base = world->secondaryLevels;
#endif
#line 371
    }
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(base, 0), levelIndex), index);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    SetN64_GetPackSection(table, 1);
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
#if __SIZEOF_POINTER__ > 4
        base = GUEST_GET(world->levels, void *);
#else
#line 388
        base = world->levels;
#endif
#line 389
    } else {
#if __SIZEOF_POINTER__ > 4
        base = GUEST_GET(world->secondaryLevels, void *);
#else
#line 390
        base = world->secondaryLevels;
#endif
#line 391
    }
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(base, 0), levelIndex), index);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    base1 = (u8 *) SetN64_GetPackSection(table, 1);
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
#if __SIZEOF_POINTER__ > 4
        base = GUEST_GET(world->levels, void *);
#else
#line 421
        base = world->levels;
#endif
#line 422
    } else {
#if __SIZEOF_POINTER__ > 4
        base = GUEST_GET(world->secondaryLevels, void *);
#else
#line 423
        base = world->secondaryLevels;
#endif
#line 424
    }
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(base, 0), levelIndex), index);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    stateBits = (u8 *)SetN64_GetPackSection(table, 1);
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

#if __SIZEOF_POINTER__ > 4
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(world->secondaryLevels, void *), 0), index), 0);
#else
#line 444
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(world->secondaryLevels, 0), index), 0);
#endif
#line 445
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    stateBits = (u8 *)SetN64_GetPackSection(table, 1);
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

#if __SIZEOF_POINTER__ > 4
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(world->value, void *), 0), index), 0);
#else
#line 462
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(world->value, 0), index), 0);
#endif
#line 463
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    stateBits = (u8 *)SetN64_GetPackSection(table, 1);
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

#if __SIZEOF_POINTER__ > 4
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(world->value, void *), 0), index), 1);
#else
#line 480
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(world->value, 0), index), 1);
#endif
#line 481
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    stateBits = (u8 *)SetN64_GetPackSection(table, 1);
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

#if __SIZEOF_POINTER__ > 4
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(world->value, void *), 0), index), 2);
#else
#line 498
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(world->value, 0), index), 2);
#endif
#line 499
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    stateBits = (u8 *)SetN64_GetPackSection(table, 1);
    mask = 1 << (triggerIndex & 7);
    i = triggerIndex;
    if (i < 0) {
        i += 7;
    }
    return (stateBits[i >> 3] & mask) != 0;
}

/* world_actorscan.CPP */
s32 Scene_GetTriggerCounterAddress(Shared_World *world, s32 triggerIndex) {
    void *packSectionResult;
#if __SIZEOF_POINTER__ > 4
    packSectionResult = SetN64_GetPackSection(GUEST_GET(world->bitSections, void *), 1);
#else
#line 513
    packSectionResult = SetN64_GetPackSection(world->bitSections, 1);
#endif
#line 514
    SetN64_GetPackSection(packSectionResult, 0);
#if __SIZEOF_POINTER__ > 4
    return GUEST_WORD(s32, SetN64_GetPackSection(packSectionResult, 1) + triggerIndex);
#else
#line 515
    return GUEST_WORD(int, SetN64_GetPackSection(packSectionResult, 1) + triggerIndex);
#endif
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
#if __SIZEOF_POINTER__ > 4
    record = GUEST_GET(world->actors, LevelActor *);
#else
#line 558
    record = world->actors;
#endif
#line 559
    world->specialActorCount = 0;
    do {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(world->specialActors[clear_index], 0);
#else
#line 561
        world->specialActors[clear_index] = 0;
#endif
#line 562
        clear_index--;
    } while (clear_index >= 0);

    if (world->actorCount > 0) {
        clear_index = 0;
        wanted_type = 14;
        do {
#if __SIZEOF_POINTER__ > 4
            if ((GUEST_GET(record->definition, struct Def *))->type == wanted_type) {
#else
#line 569
            if (((struct Def *)record->definition)->type == wanted_type) {
#endif
#line 570
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->specialActors[found], record);
#else
#line 570
                world->specialActors[found] = record;
#endif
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

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_sceneTrackedActors[4];
#else
#line 831
extern LevelActor *g_sceneTrackedActors[4];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_fragTagObjectiveActor;
#else
#line 832
extern LevelActor *g_fragTagObjectiveActor;
#endif
extern s32 Scene_GetModelIdAtIndex(Shared_World *world, s32 id);
void Scene_FindTrackedActors(Shared_World *world) {
#if __SIZEOF_POINTER__ > 4
    LevelActor *actor = GUEST_GET(world->actors, LevelActor *);
#else
#line 590
    LevelActor *actor = world->actors;
#endif
#line 591
    s32 i;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_fragTagObjectiveActor, 0);
#else
#line 592
    g_fragTagObjectiveActor = 0;
#endif
    for (i = 0; i < 4; i++) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_sceneTrackedActors[i], 0);
#else
#line 594
        g_sceneTrackedActors[i] = 0;
#endif
    }
    for (i = 0; i < world->actorCount; actor++, i++) {
#if __SIZEOF_POINTER__ > 4
        struct Def *def = GUEST_GET(actor->definition, struct Def *);
#else
#line 597
        struct Def *def = (struct Def *)actor->definition;
#endif
#line 598
        if (def->type == 3) {
            if (Scene_GetModelIdAtIndex(&g_world, def->id) == 3031) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_fragTagObjectiveActor, actor);
#else
#line 600
                g_fragTagObjectiveActor = actor;
#endif
                return;
            }
        } else if (def->type == 10) {
            switch (actor->type) {
            case 1619:
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneTrackedActors[0], actor);
#else
#line 606
                g_sceneTrackedActors[0] = actor;
#endif
                break;
            case 1620:
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneTrackedActors[1], actor);
#else
#line 609
                g_sceneTrackedActors[1] = actor;
#endif
                break;
            case 1621:
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneTrackedActors[2], actor);
#else
#line 612
                g_sceneTrackedActors[2] = actor;
#endif
                break;
            case 1622:
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_sceneTrackedActors[3], actor);
#else
#line 615
                g_sceneTrackedActors[3] = actor;
#endif
                break;
            }
        }
    }
}
