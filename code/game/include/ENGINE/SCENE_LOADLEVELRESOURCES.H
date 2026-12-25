#ifndef ENGINE_SCENE_LOADLEVELRESOURCES_H
#define ENGINE_SCENE_LOADLEVELRESOURCES_H
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL.H"
extern void Scene_UpdateActorVisibility(Shared_World *world);
extern void Scene_DispatchEnabledEntityTrigger(Shared_World *world, LevelItem *item);
#endif
