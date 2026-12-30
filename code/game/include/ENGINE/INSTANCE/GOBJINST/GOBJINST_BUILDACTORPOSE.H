#ifndef ENGINE_INSTANCE_GOBJINST_GOBJINST_BUILDACTORPOSE_H
#define ENGINE_INSTANCE_GOBJINST_GOBJINST_BUILDACTORPOSE_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/GAMEPLAY_CAMERA.H"

s32 Gobjinst_BuildActorPose(LevelActor *actor, void *modelPack, void *model);
void Gobjinst_DrawVisibleCachedActor(LevelActor *object, GameplayCamera *camera);
#endif
