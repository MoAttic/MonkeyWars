#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_MOVINGAI_H
#define RENDER_MOVINGAI_H
#include "COMMON/CALLBACK_TYPES.H"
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
extern int MovingAI_GetDeviceHealth(struct LevelActor *levelActor, struct Dest *behavior);
extern void MovingAI_DisableTriggerActor(struct Trigger *triggerRecord);
extern void MovingAI_InitializeMotionDispatch(struct LevelActor *levelActor, struct Dest *behavior);
extern s32 MovingAI_CanSpawnActorKind(s32 actorKind);
extern void MovingAI_EnableTriggerActor(struct Trigger *triggerRecord);
extern void MovingAI_RequestMotionAnimation(void *a, struct Dest *b, s32 c);
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
struct LevelActor;
struct Dest;
struct Trigger;
void MovingAI_ClearActorStateActive(struct LevelActor *actor, struct Dest *unusedBehavior, struct Trigger *unusedTriggerRecord);
void MovingAI_InitializeDeviceHealth(LevelActor *actor, Dest *deviceState);
int MovingAI_IsActorStateActive(void *actor);
void MovingAI_RequestInactiveOnEvent(struct LevelActor *a, struct Dest *b);
void MovingAI_SetActorStateActive(struct LevelActor *actor, struct Dest *unusedBehavior, struct Trigger *unusedTriggerRecord);
void MovingAI_SpawnConfiguredModelEffect(LevelActor *actor, Dest *owner, Params params, s32 kind);
void MovingAI_SpawnConfiguredSceneEffect(LevelActor *actor, Dest *spawnState, Triple spawnPosition, Triple spawnColor, void *spawnOwner, s32 spawnId, void *spawnCount);
void MovingAI_SpawnSceneEffectAtPosition(void *actor, Dest *spawnState, Triple effectPosition, s32 unused5, s32 effectKind);
void MovingAI_UpdateTriggerDelay(LevelActor *actor, Dest *motionState);
#endif
