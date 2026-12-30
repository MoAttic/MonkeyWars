#ifndef LEVEL_ACTIONHIT_H
#define LEVEL_ACTIONHIT_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJRECAT30.H"

extern void Action_EnableTriggerActor(struct Trigger *triggerRecord);
extern void Action_DisableTriggerActor(struct Trigger *triggerRecord);
extern void Action_SetEnterHandler(struct LevelActor *levelActor, struct Dest *behavior);

#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
struct LevelActor;
struct Dest;
struct Trigger;
void Action_ActivateActorAndClearMotion(struct LevelActor *actor, Dest *motionState);
void Action_DeactivateBreakable(LevelActor *breakableHitContext, struct Dest *unusedBehavior);
int Action_IsActorStateActive(void *actor);
void Action_NotifyActorActivated(LevelActor *actor);
void Action_NotifyActorDeactivated(LevelActor *actor);
void Action_RequestActiveState(struct LevelActor *a, struct Dest *b, struct Trigger *unusedTriggerRecord);
void Action_RequestInactiveState(struct LevelActor *a, struct Dest *b, struct Trigger *unusedTriggerRecord);
void Action_ResolveBreakableHit(LevelActor *breakableHitContext, Dest *hitState);
void Action_ToggleActorState(struct LevelActor *actor, struct Dest *requestContext);
void Action_UpdateBreakableHit(LevelActor *ctx, Dest *hit);
#endif
