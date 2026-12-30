#ifndef RENDER_TRIGGERED_UPDATETRIGGEREDMOTION_H
#define RENDER_TRIGGERED_UPDATETRIGGEREDMOTION_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/REC.H"

extern void Triggered_SetPairedDefinitionBytes(struct LevelActor *levelActor,
                                               struct Dest *behavior,
                                               struct Trigger *triggerRecord);
extern void Triggered_DisableTriggeredActorState(struct Trigger *triggerRecord);
extern void Triggered_EnableTriggeredActorState(struct Trigger *triggerRecord);

extern void Triggered_InitializeMotionState(struct LevelActor *levelActor, struct Dest *behavior);
int Triggered_SelectMotionSound(struct LevelActor *levelActor, struct Dest *behavior);

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LISTHEADER.H"
struct LevelActor;
struct Dest;
struct Trigger;
void Triggered_AdvancePathMotion(struct LevelActor *levelActor, Dest *pathState);
void Triggered_ClearCollisionAndActivate(LevelActor *actor, struct Dest *unusedBehavior, struct Trigger *unusedTriggerRecord);
void Triggered_DeactivateForSequence(LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord);
void Triggered_PositionPlatformRider(SharedPlayer *actor, Dest *rider);
void Triggered_RequestTrackAndDeactivate(LevelActor *actor, void *unusedContext, void *trackRequest);
void Triggered_RequestTrackById(void *trackRequest);
void Triggered_ResetMotionState(struct LevelActor *object, struct Dest *state);
void Triggered_StartTriggerAnimation(struct LevelActor *actor, struct Dest *motionState, Trigger *trigger);
void Triggered_TestActorStateCallback(void *actorHandle);
void Triggered_UpdateTriggeredMotion(SharedPlayer *actor, Dest *motion);
#endif
