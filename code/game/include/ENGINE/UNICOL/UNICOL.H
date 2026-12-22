#ifndef ENGINE_UNICOL_UNICOL_H
#define ENGINE_UNICOL_UNICOL_H
#include "COMMON/GROUP.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
extern s32 CCollision_SweepUniformExtent(LevelActor *actor, CVector3 startPosition, CVector3 endPosition, CCollisionInfo2_t *sweepSurfaceSettings, f32 sweepExtent);
extern s32 CCollision_SweepWithWorkBuffer(LevelActor *actor, ActorMotion *motionWork, CVector3 first, CVector3 second, CCollisionInfo2_t *motionSettings);
#endif
