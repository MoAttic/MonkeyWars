#ifndef ENGINE_INSTANCE_GOBJINST_GOBJINST_REQUESTANIMATEDMODELVARIANT_H
#define ENGINE_INSTANCE_GOBJINST_GOBJINST_REQUESTANIMATEDMODELVARIANT_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"

f32 Gobjinst_GetRootMeanSquareScale(void *target);
void **Gobjinst_RequestAnimatedModelVariant(LevelActor *actor, s32 variantIndex);
#endif
