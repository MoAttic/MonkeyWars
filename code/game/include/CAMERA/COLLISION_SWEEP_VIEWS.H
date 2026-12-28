#include "PORT/PTR_OPS.H"
#line 1
#ifndef CAMERA_COLLISION_SWEEP_VIEWS_H
#define CAMERA_COLLISION_SWEEP_VIEWS_H
#include "COMMON/GROUP.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/SHAREDPLAYER.H"
struct UnicolMotionSettings {
    s32 flags;
    u8 ground_behavior;
    u8 instance_behavior;
    s32 w[5];
};
extern s32 CCollision_TraceActorMotion(ActorMotion *object);
extern void CCollision_SetSweepRange(ActorMotion *range, f32 low, float mid, f32 high, f32 extra);
extern s32 Unicol_MoveActorWithCollision(LevelActor *actor, CVector3 position, u32 *flags, f32 frameStep);
extern s32 CCollision_SweepUniformExtent(LevelActor *actor, CVector3 startPosition, CVector3 endPosition, CCollisionInfo2_t *sweepSurfaceSettings, f32 sweepExtent);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
