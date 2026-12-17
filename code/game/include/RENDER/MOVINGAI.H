#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef RENDER_MOVINGAI_H
#define RENDER_MOVINGAI_H
#include "COMMON/REC.H"
#include "COMMON/SHAREDPLAYER.H"
struct MovingPlatformMotionStateView {
    char pad0[0x35];
    s8 animation;
    char pad36;
    s8 state;
    char pad38[4];
    s32 flags;
    char pad40[4];
    f32 timer;
    char pad48[0xC];
    CVector3 pos;
    char pad60[4];
    f32 throttle;
    char pad68[0x34];
    f32 baseYaw;
    CVector3 base;
    char padAC[0x78];
    f32 triggerTime;
    CVector3 shake;
    char pad134[8];
    f32 phase;
};
struct PathMotionInterpolationState {
    char pad0[0x54];
    f32 nextPositionX;
    f32 nextPositionY;
    f32 nextPositionZ;
    char pad5C[0x34];
    u8 pathCursor;
    char pad94[0x9F];
    f32 secondaryAngle;
    f32 tertiaryAngle;
    char pad138[0x4];
    f32 previousDirectionX;
    f32 previousDirectionY;
    f32 previousDirectionZ;
    f32 directionBlend;
    f32 directionX;
    f32 directionY;
    f32 directionZ;
    f32 initialSecondaryAngle;
    f32 initialHeading;
    f32 initialTertiaryAngle;
    f32 movementSpeed;
    f32 pauseRemaining;
};
struct Rec {
    char pad0[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr a;
#else
#line 53
    void *a;
#endif
#line 54
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr b;
#else
#line 54
    void *b;
#endif
#line 55
};
struct PathMotionActorView {
    char pad0[0x8];
    TriggeredPathActorPositionWords positionX;
    f32 positionY;
    f32 positionZ;
    char pad10[0x24];
    s32 inputFlags;
    char pad38[0x30];
    f32 heading;
};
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
struct MovingPlatformTrackView {
    char prefix[20];
    struct CPlatformIntelligence segment;
};
struct MovingActorGameFlagView {
    u8 gameFlag;
};
struct MovingPlatformActorView {
    char pad0[8];
    f32 x;
    f32 y;
    f32 z;
    s32 model;
#if __SIZEOF_POINTER__ > 4
    union { N64cGuestPtr track; N64cGuestPtr motionTrack; };
#else
#line 94
    union { char *track; struct MovingPlatformTrackView *motionTrack; };
#endif
#line 95
    char pad1C[0x1C];
    u32 inputFlags;
    char pad3C[0x30];
    f32 yaw;
    char pad70[0x90];
    u32 flags;
};
extern int MovingAI_GetDeviceHealth(void *unused0, struct Dest *deviceState);
extern void MovingAI_DisableTriggerActor(struct Trigger *trigger);
extern void MovingAI_InitializeMotionDispatch(struct LevelActor *actor, struct ActorMotionState *motionState);
extern void MovingAI_DeviceHealthNoOp(void);
extern s32 MovingAI_CanSpawnActorKind(s32 actorKind);
extern void MovingAI_EnableTriggerActor(struct Trigger *trigger);
extern void MovingAI_RequestMotionAnimation(void *a, struct ActorMotionState *b, s32 c);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_MOVINGAI_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_MOVINGAI_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
