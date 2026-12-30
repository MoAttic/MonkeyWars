#ifndef ENGINE_INSTANCE_GASTATE_ADVANCEROOTMOTION_DATA_H
#define ENGINE_INSTANCE_GASTATE_ADVANCEROOTMOTION_DATA_H
#include "COMMON/LOCALDECODERANGE.H"
extern void Gobjinst_DispatchAnimationIntervalEvents(char *,void *,f32,f32);

#include "TYPES.H"
#include "COMMON/VECTOR3.H"
void Gobjinst_ApplyImpactBoneTwist(char *actor, char *twistState, char *boneMatrix, CVector3 impactPosition, CVector3 impactDirection, s32 hitBoneIndex);
void Gobjinst_ApplyTimedMatrixWobble(void *actor, s32 flags, f32 *matrix);
#endif
