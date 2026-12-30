#ifndef RENDER_PLAYERMATRIX_H
#define RENDER_PLAYERMATRIX_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/REC.H"
#include "WORLD/INTEGERSTATE170.H"

extern void Device_BuildPlayerMatrix(struct LevelActor *levelActor, struct Dest *behavior);
extern void PlayerMatrix_ClearUnsupportedOpenFlag(struct LevelActor *levelActor, struct Dest *behavior);

extern void PlayerMatrix_EnableEventActor(struct Trigger *triggerRecord);
extern void PlayerMatrix_EnableCollisionFlags(struct LevelActor *levelActor,
                                              struct Dest *behavior,
                                              struct Trigger *triggerRecord);
extern void PlayerMatrix_ClearUnsupportedCloseFlag(struct LevelActor *levelActor, struct Dest *behavior);
extern void PlayerMatrix_DisableEventActor(struct Trigger *triggerRecord);
extern void PlayerMatrix_MarkCloseRequested(struct LevelActor *levelActor,
                                            struct Dest *behavior,
                                            struct Trigger *triggerRecord);
extern void PlayerMatrix_MarkOpenAndResetTimer(struct LevelActor *levelActor,
                                               struct Dest *behavior,
                                               struct Trigger *triggerRecord);
extern void PlayerMatrix_ClearCollisionBit(struct LevelActor *levelActor,
                                           struct Dest *behavior,
                                           struct Trigger *triggerRecord);

#include "COMMON/LEVEL_ACTOR.H"
struct Dest;
struct Trigger;
struct LevelActor;
void PlayerMatrix_ActivateMotion(LevelActor *actor, struct Dest *unusedBehavior, struct Trigger *unusedTriggerRecord);
void PlayerMatrix_AdvanceClosing(struct LevelActor *object, struct Dest *state);
void PlayerMatrix_AdvanceOpening(struct LevelActor *object, struct Dest *state);
void PlayerMatrix_DeactivateMotion(LevelActor *actor, struct Dest *unusedBehavior, struct Trigger *unusedTriggerRecord);
void PlayerMatrix_DispatchCloseLinks(struct LevelActor *object, struct Dest *behavior);
void PlayerMatrix_DispatchOpenLinks(struct LevelActor *object, struct Dest *behavior);
void PlayerMatrix_RequestClose(LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord);
void PlayerMatrix_RequestOpen(LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord);
void PlayerMatrix_UpdateClosingDelay(struct LevelActor *object, struct Dest *state);
void PlayerMatrix_UpdateOpeningDelay(struct LevelActor *object, struct Dest *state);
#endif
