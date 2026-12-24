#ifndef SCENE_SCENE_LOADLEVELRESOURCES_H
#define SCENE_SCENE_LOADLEVELRESOURCES_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/SCENERECAT10C0.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "COMMON/WORLD.H"
extern void Scene_CollectLevelSwitches(Shared_World *world);
extern void Scene_BuildPlacedInstances(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
extern void Scene_UpdateActorVisibility(Shared_World *world);
#endif
