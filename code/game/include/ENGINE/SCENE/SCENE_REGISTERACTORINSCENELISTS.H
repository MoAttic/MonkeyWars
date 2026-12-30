#ifndef ENGINE_SCENE_SCENE_REGISTERACTORINSCENELISTS_H
#define ENGINE_SCENE_SCENE_REGISTERACTORINSCENELISTS_H
#include "TYPES.H"
#include "COMMON/WORLD.H"
#include "COMMON/LEVEL_ACTOR.H"

void Scene_ApplyDamageToTypeOneActors(Shared_World *world, s32 damage, s32 flags);
void Scene_DispatchSecondaryTriggersOfKind(void *world, s32 triggerKind);
void Scene_RegisterActorInSceneLists(Shared_World *world, LevelActor *object);
#endif
