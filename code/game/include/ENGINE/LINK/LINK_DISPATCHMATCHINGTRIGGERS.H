#ifndef ENGINE_LINK_LINK_DISPATCHMATCHINGTRIGGERS_H
#define ENGINE_LINK_LINK_DISPATCHMATCHINGTRIGGERS_H
#include "TYPES.H"
struct LevelActor;

void Link_ActivateTrigger(void *trigger);
void Link_DispatchActorLinks(struct LevelActor *actor, s32 event, void *context);
void Link_DispatchObjectLinks(void *actorAddress, s32 event, void *actor);
#endif
