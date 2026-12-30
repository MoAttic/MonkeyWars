#ifndef ENGINE_INSTANCE_GOBJINST_GOBJINST_BUILDACTORTRANSFORM_H
#define ENGINE_INSTANCE_GOBJINST_GOBJINST_BUILDACTORTRANSFORM_H
#include "TYPES.H"
struct LevelActor;
struct Dest;

void Gobjinst_BuildActorTransform(struct LevelActor *levelActor, struct Dest *unusedBehavior);
s32 Gobjinst_BuildAnimatedPose(void *actorStorage, s32 resourceRequestMode);
s32 Gobjinst_RequestAnimationKind(void *a, s32 c, s32 flag);
#endif
