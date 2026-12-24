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
#endif
