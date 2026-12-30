#include "PORT/PTR_OPS.H"
#line 1
#ifndef LEVEL_ACTION_UPDATEBREAKABLEPROXIMITY_H
#define LEVEL_ACTION_UPDATEBREAKABLEPROXIMITY_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/VECTOR4F.H"
extern void Actionai_SetDrawHandler(struct LevelActor *levelActor, struct Dest *behavior);
extern void Actionai_CopyTrackBytes(struct LevelActor *levelActor, struct Dest *behavior);
extern void Actionai_DisableTrigger(struct Trigger *triggerRecord);
extern void Actionai_InitBreakableMotion(struct LevelActor *levelActor, struct Dest *behavior);
extern int Actionai_UpdateHealthFlag(struct LevelActor *levelActor, struct Dest *behavior);
extern void Actionai_ClearMotionFlags(struct LevelActor *levelActor, struct Dest *behavior);
extern void Actionai_EnableTrigger(struct Trigger *triggerRecord);
extern int Actionai_UpdateTriggerFlag(struct LevelActor *levelActor, struct Dest *behavior);
struct Lookup;
void Actionai_DrawFadedActor(struct LevelActor *levelActor,
                             struct Dest *behavior,
                             struct ActorRenderSettings *settings);
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct LevelActor;
struct Dest;
struct Trigger;
void Action_ActivateBreakableState(struct LevelActor *levelActor, struct Dest *state);
void Action_ClearBreakableState(struct LevelActor *actor, struct Dest *actorMotionState);
void Action_RequestStateOff(struct LevelActor *a, struct Dest *b, struct Trigger *unusedTriggerRecord);
void Action_RequestStateOn(struct LevelActor *a, struct Dest *b, struct Trigger *unusedTriggerRecord);
void Action_SetBreakableState(struct LevelActor *actor, struct Dest *unusedBehavior);
void Action_UpdateBreakableProximity(LevelActor *self, Dest *hit);
#endif
