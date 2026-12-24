#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_MOVINGAI_H
#define RENDER_MOVINGAI_H
#include "COMMON/REC.H"
#include "COMMON/SHAREDPLAYER.H"
struct PathMotionWaypoint {
    Triple pos;
    char pad8[0x4];
    f32 headingDegrees;
    u16 flags; /* 0x14 m_wFlags */
    u16 idleAnimFlags; /* 0x16 m_wIdleAnimFlags */
    char pad18[0x4];
    f32 arrivalRadius;
    f32 directionBlendRate;
    f32 targetSpeed;
    f32 secondaryAngleDegrees;
    f32 tertiaryAngleDegrees;
    f32 speedCurvePhase;
    f32 pauseDuration;
};
_Static_assert(sizeof(struct PathMotionWaypoint) == 0x38, "path motion waypoint record");
struct MovingActorGameFlagView {
    u8 gameFlag;
};
extern int MovingAI_GetDeviceHealth(void *unused0, struct Dest *deviceState);
extern void MovingAI_DisableTriggerActor(struct Trigger *trigger);
extern void MovingAI_InitializeMotionDispatch(struct LevelActor *actor, struct Dest *motionState);
extern void MovingAI_DeviceHealthNoOp(void);
extern s32 MovingAI_CanSpawnActorKind(s32 actorKind);
extern void MovingAI_EnableTriggerActor(struct Trigger *trigger);
extern void MovingAI_RequestMotionAnimation(void *a, struct Dest *b, s32 c);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
