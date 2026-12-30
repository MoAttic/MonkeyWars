#ifndef ENGINE_UNICOL_UNICOL_UNICOL_H
#define ENGINE_UNICOL_UNICOL_UNICOL_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/VECTOR3.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/MOTION_STEP.H"

s32 CCollision_SweepPoint(LevelActor *actor, CVector3 startPosition, CVector3 desired, CCollisionInfo2_t *motionSettings);
s32 CCollision_SweepWithWorkBuffer(LevelActor *actor, ActorMotion *motionWork, CVector3 first, CVector3 second, CCollisionInfo2_t *motionSettings);
s32 Unicol_SweepActorMotion(LevelActor *actor, CVector3 startPosition, CVector3 endPosition, CCollisionInfo2_t *motionSettings, f32 reach, f32 radius, f32 height, f32 baseOffset);
#endif
