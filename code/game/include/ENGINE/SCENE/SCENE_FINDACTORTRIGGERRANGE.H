#ifndef ENGINE_SCENE_SCENE_FINDACTORTRIGGERRANGE_H
#define ENGINE_SCENE_SCENE_FINDACTORTRIGGERRANGE_H
#include "TYPES.H"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/SHAREDPLAYER.H"

void Scene_ActivateTriggersOfKind(Shared_World *world, s32 triggerKind);
void Scene_FindActorTriggerRange(char *world, void *levelActor, uintptr_t *firstIndex, s32 *lastIndex);
s32 Scene_FindAlternateTriggerRange(char *world, u16 *triggerIds, uintptr_t *firstIndex, s32 *lastIndex);
s32 Scene_FindIndexedModelObject(const Shared_World *world, s32 resourceKey);
void *Scene_ResolveFloorPolygon(void *triangle, CVector3 *position);
void Scene_SpawnUnrotatedEffect(Shared_World *world, void *room, Triple position, s32 modelId, f32 lifetime);
s32 Scene_TestTriggerKindFlags(char *object, s32 type);
#endif
