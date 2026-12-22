#ifndef ENGINE_SCENE_LOADLEVELRESOURCES_H
#define ENGINE_SCENE_LOADLEVELRESOURCES_H
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/WORLD.H"
extern void Scene_UpdateActorVisibility(void *);
extern void Scene_DispatchEnabledEntityTrigger(Shared_World *world, Entity*entity);
#endif
