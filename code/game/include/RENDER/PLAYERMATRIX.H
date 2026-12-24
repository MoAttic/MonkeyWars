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
#endif
