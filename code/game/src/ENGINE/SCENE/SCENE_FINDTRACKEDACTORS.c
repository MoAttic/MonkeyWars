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

#include "SCENE/LEVEL_SECTIONS.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "RENDER/TIMED_SESSION_TRANSITIONS.H"
extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;

/* Level section 8 of the pack schema holds the level name. */
enum { LEVEL_NAME_SECTION = 8 };



extern void Scene_ReleaseCachedLevelData(Shared_World *world);

extern s32 LocatePackSection(void *, s32, s32, s32 *);


extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);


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
    return r2->data + ((ptrdiff_t)c * field);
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
            Graphu64_SubtractVectors(&position, queryPosition, (CVector3 *)item);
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

/**
 * Copies the name of a level from its pack section, whether or not the level is loaded.
 * @param world The scene, unused because the name comes straight from the pack.
 * @param type Level id.
 * @param levelName Buffer that receives the name bytes, zero filled to the limit.
 * @param maximumBytes Size limit of the copy.
 */
void Scene_CopyLevelName(Shared_World *world, s32 type, void *levelName, s32 maximumBytes) {
    (void)world;
    Cache_LevelSectionCopy((uint32_t)type, LEVEL_NAME_SECTION, levelName, maximumBytes);
}

void *Scene_GetBlLevelData(Shared_World *world, s32 record) {
    s32 sectionSize;
    void **resource;
    s32 key;
    s32 size;
    s32 one;

    if (world->resourceHandle == 0 || world->resourceKey != record) {
        Scene_ReleaseCachedLevelData(world);
        if (world->challengeFile != 0) {
            size = 16;
            one = 1;
            resource = (void **)Cache_RequestResource(0, (u32)world->challengeFile,
                                     (u32)world->challengeFile,
                                     (u32)world->challengeFileSize, (u32)size, 0, 0,
                                     g_sceneResourceRequestSpareDe, (u32)one);
            if (resource != 0) {
                key = LocatePackSection(((void *)(((uintptr_t)(*(void **)resource)))), world->challengeFile,
#line 135
                                    record, &sectionSize);
                Cache_ReleaseResource(0, (void *)resource);
                world->resourceHandle = Cache_RequestResource(0, (u32)key, (u32)key, (u32)sectionSize, (u32)size, 0,
                                   (void *)&CResource_UnpackRequest, g_sceneUnpackRequestSpare, (u32)one);
                if (world->resourceHandle != 0) {
                    world->resourceKey = record;
#line 141
                } else {
                    return 0;
                }
            }
        }
    }
    if (((uintptr_t)(world->resourceHandle))!= 0) {
#line 148
        return ((void *)(*((void **)(world->resourceHandle))));
#line 149
    }
    return 0;
}

void Scene_ReleaseCachedGeometry(void *world) {
    Shared_World *scene = world;
    if (scene->geometryHandle) {
        void **list = (void **)GetPackSection(scene->geometryCache, 0);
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
    ((Shared_World *)object)->drawableCount = 0;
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
 * 0.5 at boot), not by a constant 1.0 (ROM 0x8028D67C: lwc1 0x2988 from 0x800D0000, then add.s). The queued objects
 * share this one phase of the scene. The world clock turns the pickups and is not touched. */
void Scene_UpdateStaticEventInstances(Shared_World *scene)
{
  f32 nextEventPhase;
  void *object;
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
  if (scene->queuedCount > first_index)
  {
    do
    {
      object = scene->queued[instanceIndex];
      Statinst_DispatchAttachmentEvents(object, dispatchAll);
      instanceIndex += 1;
    }
    while (instanceIndex < scene->queuedCount);
  }
}

s32 Scene_GetLevelActorIndex(void *container, void *actorStorage) {
    Shared_World *scene = container;
    LevelActor *actor = actorStorage;
    void *base;

    if (((u32)actor->flags & 0x80000u) || scene->actorCount <= 0) {
        return -1;
    }
    base = ((void *)(scene->actors));
#line 243
    if (actorStorage >= base &&
        (char *)actorStorage <= (char *)base + (size_t)(scene->actorCount - 1) * sizeof(LevelActor)) {
        return (s32)((size_t)((char *)actorStorage - (char *)base) / sizeof(LevelActor));
#line 246
    }
    return -1;
}

void Scene_FindSelectedTriggerRange(char *world, s32 useAlternateRecords, s32 group, void **recordsOutput, s32 *countOutput) {
    s32 firstRecordIndex;
    s32 lastRecordIndex;
    void *recordIndex;
    s32 recordCount;
    s32 offset;

    if (useAlternateRecords != 0) {
        recordIndex = ((Shared_World *)(void *)world)->alternateRecordIndex;
        recordCount = ((Shared_World *)(void *)world)->alternateRecordCount;
    } else {
        recordIndex = ((Shared_World *)(void *)world)->recordIndex;
#line 262
        recordCount = ((Shared_World *)(void *)world)->recordCount;
    }
    if (Defs_FindSortedGroupRange((u32 *)recordIndex, recordCount, (u32)group, &firstRecordIndex, &lastRecordIndex) != 0) {
#line 265
        offset = firstRecordIndex * 20;
        if (useAlternateRecords != 0) {
            *recordsOutput = (char *)((Shared_World *)(void *)world)->alternateRecordArray + offset;
        } else {
            *recordsOutput = (char *)((Shared_World *)(void *)world)->recordArray + offset;
#line 270
        }
        *countOutput = (lastRecordIndex - firstRecordIndex) + 1;
    } else {
        *recordsOutput = NULL;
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
    Cinema_SetLoopMode(0);
    Cinema_SetResponse(g_sceneTransitionCinemaResponseDe);
    /* the transition covers the whole reference viewport of the video mode in use, whatever its size */
    Cinema_SetViewport(g_hudReferenceViewportWidth, g_hudReferenceViewportHeight, 0, 0);
}

void Scene_CacheBlLevelData(Shared_World *world, s32 sectionIndex) {
    s32 sectionSize;
    void **resource;
    s32 key;
    s32 size;
    s32 one;

    if (world->resourceHandle == 0 || world->resourceKey != sectionIndex) {
        Scene_ReleaseCachedLevelData(world);
        if (world->challengeFile != 0) {
            size = 16;
            one = 1;
            resource = (void **)Cache_RequestResource(0, (u32)world->challengeFile,
                                     (u32)world->challengeFile,
                                     (u32)world->challengeFileSize, (u32)size, 0, 0,
                                     g_sceneResourceRequestSpareDe, (u32)one);
            if (resource != 0) {
                key = LocatePackSection(((void *)(((uintptr_t)(*(void **)resource)))), world->challengeFile,
#line 331
                                    sectionIndex, &sectionSize);
                Cache_ReleaseResource(0, (void *)resource);
                world->resourceHandle = Cache_RequestResource(0, (u32)key, (u32)key, (u32)sectionSize, (u32)size, 0,
                                   (void *)&CResource_UnpackRequest, g_sceneUnpackRequestSpare, (u32)one);
                if (world->resourceHandle != 0) {
                    world->resourceKey = sectionIndex;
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

void Scene_AccessLevelStateSection(Shared_World *world, s32 usePrimaryLevels, s32 index, s32 levelIndex) {
    void *base;
    void *table;

    if (usePrimaryLevels != 0) {
        base = ((void *)(world->bitSections));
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

/* Section 1 of a state table holds one bit for each index. An index outside it names no bit. */
static u8 *stateByte(void *table, s32 bitIndex) {
    if (bitIndex < 0 || bitIndex / 8 >= GetPackSectionSize((s32 *)table, 1)) return 0;
    return (u8 *)GetPackSection(table, 1) + bitIndex / 8;
}

static void writeStateBit(void *table, s32 bitIndex, s32 enabled) {
    u8 *byte = stateByte(table, bitIndex);
    const u32 mask = 1u << ((u32)bitIndex % 8u);
    if (!byte) return;
    *byte = (u8)(enabled ? (u32)*byte | mask : (u32)*byte & ~mask);
}

static s32 readStateBit(void *table, s32 bitIndex) {
    const u8 *byte = stateByte(table, bitIndex);
    return byte && ((u32)*byte & (1u << ((u32)bitIndex % 8u))) != 0u;
}

/* The state table of one level: kind 0 holds the actors, 1 the records and 2 the triggers. */
static void *levelStateTable(void *levels, s32 level, s32 kind) {
    return GetPackSection(GetPackSection(GetPackSection(levels, 0), level), kind);
}

static void *selectedLevels(const Shared_World *world, s32 usePrimaryLevels) {
    return (void *)(usePrimaryLevels != 0 ? world->bitSections : world->secondaryLevels);
}

void Scene_SetSelectedLevelStateBit(Shared_World *world, s32 usePrimaryLevels, s32 index, s32 levelIndex, s32 bitIndex, s32 enabled) {
#line 389
    writeStateBit(levelStateTable(selectedLevels(world, usePrimaryLevels), levelIndex, index), bitIndex, enabled);
}

s32 Scene_TestSelectedLevelStateBit(Shared_World *world, s32 usePrimaryLevels, s32 index, s32 levelIndex, s32 bitIndex) {
#line 422
    return readStateBit(levelStateTable(selectedLevels(world, usePrimaryLevels), levelIndex, index), bitIndex);
}

s32 Scene_TestSecondaryLevelBit(void *worldStorage, s32 index, s32 bitIndex) {
    Shared_World *world = worldStorage;
#line 445
    return readStateBit(levelStateTable((void *)world->secondaryLevels, index, 0), bitIndex);
}

s32 Scene_TestActorBitForLevel(Shared_World *world, s32 index, s32 actorIndex) {
#line 463
    return readStateBit(levelStateTable((void *)world->bitSections, index, 0), actorIndex);
}

s32 Scene_TestRecordBitForLevel(Shared_World *world, s32 index, s32 recordIndex) {
#line 481
    return readStateBit(levelStateTable((void *)world->bitSections, index, 1), recordIndex);
}

s32 Scene_TestTriggerBitForLevel(Shared_World *world, s32 index, s32 triggerIndex) {
#line 499
    return readStateBit(levelStateTable((void *)world->bitSections, index, 2), triggerIndex);
}

/* world_actorscan.CPP */
u8 *Scene_GetTriggerCounterAddress(Shared_World *world, s32 triggerIndex) {
    void *sections = GetPackSection(((void *)(world->bitSections)), 1);
#line 514
    if (triggerIndex < 0 || triggerIndex >= GetPackSectionSize((s32 *)sections, 1)) return 0;
    return (u8 *)GetPackSection(sections, 1) + triggerIndex;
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
            if ((((LevelActor *)(record->definition)))->kind == wanted_type) {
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
extern struct LevelActor *g_fragTagObjectiveActor;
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
        ActorDefinitionModelRecord *def = ((ActorDefinitionModelRecord *)(actor->definition));
#line 598
        if (def->kind == 3) {
            if (Scene_GetModelIdAtIndex(&g_world, def->modelIndex) == 3031) {
                ((g_fragTagObjectiveActor) = (actor));
                return;
            }
        } else if (def->kind == 10) {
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
            default:
                break;
            }
        }
    }
}
