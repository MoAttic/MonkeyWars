#ifndef AI_DEVICES_DEVICECALLBACK_DEVICECALLBACK_H
#define AI_DEVICES_DEVICECALLBACK_DEVICECALLBACK_H
#include "COMMON/LEVEL_ACTOR.H"

struct LevelActor;
struct Dest;
struct Trigger;

void Device_RequestAndSetActiveState(struct LevelActor *actor, struct Dest *requestContext, struct Trigger *unusedTriggerRecord);
void Device_RespondToActivation(LevelActor *actor, struct Dest *responseContext);
#endif
