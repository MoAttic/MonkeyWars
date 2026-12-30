#ifndef SCENE_SCENE_FINDTRACKEDACTORS_H
#define SCENE_SCENE_FINDTRACKEDACTORS_H
#include "COMMON/WORLDRECAT1B6A4.H"
#include "COMMON/WORLD.H"
#include "COMMON/COLORENTRY.H"
#include "ENGINE/SCENE_SETLEVELACTORSTATEBIT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern void Scene_ReleaseCachedGeometry(void *);
extern void Scene_CollectVisibleEffects(void *world);
extern void Scene_ClearTransparentInstanceCount(void *object);
extern void Scene_UpdateStaticEventInstances(Shared_World *);
extern s32 Scene_GetLevelActorIndex(void *container, void *);
extern void Scene_FindSelectedTriggerRange(char *world, s32, s32, void **, s32 *);
extern void Scene_CacheBlLevelData(Shared_World *world, s32);
extern void Scene_AccessLevelStateSection(Shared_World *, s32, s32 index, s32);
extern void Scene_SetSelectedLevelStateBit(Shared_World *, s32, s32 index, s32, s32, s32);
extern s32 Scene_TestSelectedLevelStateBit(Shared_World *, s32, s32 index, s32, s32);
extern s32 Scene_TestSecondaryLevelBit(void *, s32 index, s32);
extern s32 Scene_TestActorBitForLevel(Shared_World *, s32 index, s32);
extern s32 Scene_TestRecordBitForLevel(Shared_World *, s32 index, s32);
extern s32 Scene_TestTriggerBitForLevel(Shared_World *, s32 index, s32);
extern u8 *Scene_GetTriggerCounterAddress(Shared_World *world, s32);
extern void Scene_SwapDistanceSortEntries(void *, void *);
extern s32 Scene_CompareDistanceAscending(WorldSortEntry *, WorldSortEntry *);
extern s32 Scene_CompareDistanceDescending(void *, void *);
extern void Scene_CollectTypeFourteenActors(Shared_World *world);
extern void Scene_FindTrackedActors(Shared_World *world);

#include "TYPES.H"
void Scene_CopyLevelName(Shared_World *world, s32 type, void *levelName, s32 maximumBytes);
s32 Scene_FindNearestRouteFrame(void *worldPointer, s32 routeIndex, void *queryPosition);
void *Scene_GetBlLevelData(Shared_World *world, s32 record);
void *Scene_GetPlatformRoutePoint(void *a, s32 b, s32 c);
#endif
