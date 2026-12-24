#ifndef LEVEL_ACTIONHIT_H
#define LEVEL_ACTIONHIT_H
#include "COMMON/CALLBACK_TYPES.H"
#include "COMMON/OBJRECAT30.H"

extern void Action_EnableTriggerActor(struct Trigger *triggerRecord);
extern void Action_DisableTriggerActor(struct Trigger *triggerRecord);
extern void Action_SetEnterHandler(struct LevelActor *levelActor, struct Dest *behavior);
#endif
