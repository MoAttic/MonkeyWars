#include "PORT/PTR_OPS.H"
#line 1
#ifndef CAMERA_COLLISION_SWEEP_VIEWS_H
#define CAMERA_COLLISION_SWEEP_VIEWS_H
#include "COMMON/GROUP.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MOTION_STEP.H"
#include "COMMON/SHAREDPLAYER.H"
struct CollisionState {
    s32 active0;
    u8 pad[0x98];
    s32 active9c;
};
struct UnicolMotionSettings {
    s32 flags;
    u8 ground_behavior;
    u8 instance_behavior;
    u8 pad[2];
    s32 w[5];
};
struct Access_s32_C4 {
    char pad[0xC4];
    s32 field;
};
struct Access_s32_D0 {
    char pad[0xD0];
    s32 field;
};
struct Group {
    void *lead;
#line 29
    char pad4[0x24];
    char members[1];
};
struct VectorPair {
    CVector3 first;
    CVector3 second;
    char pad[8];
};
struct Access_s8_E6 {
    char pad[0xE6];
    s8 field;
};
extern s32 CCollision_TraceActorMotion(ActorMotion *object);
extern void CCollision_SetSweepRange(ActorMotion *range, f32 low, float mid, f32 high, f32 extra);
extern s32 Unicol_MoveActorWithCollision(LevelActor *actor, CVector3 position, u32 *flags);
extern s32 CCollision_SweepUniformExtent(LevelActor *actor, CVector3 startPosition, CVector3 endPosition, CCollisionInfo2_t *sweepSurfaceSettings, f32 sweepExtent);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
