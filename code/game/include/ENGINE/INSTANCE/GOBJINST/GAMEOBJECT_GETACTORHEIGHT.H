#ifndef ENGINE_INSTANCE_GOBJINST_GAMEOBJECT_GETACTORHEIGHT_H
#define ENGINE_INSTANCE_GOBJINST_GAMEOBJECT_GETACTORHEIGHT_H
struct ResourceLoadRequest;

void GameObject_BuildLitActorResource(uintptr_t argument, struct ResourceLoadRequest *loadRequest);
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
f32 Gobjinst_GetActorHeight(LevelActor *actor);
f32 Gobjinst_GetActorRadius(LevelActor *actor);
s32 InstHdr_CanActorReceiveInteraction(LevelActor *actor);
#endif
