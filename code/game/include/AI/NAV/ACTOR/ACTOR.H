#ifndef AI_NAV_ACTOR_ACTOR_H
#define AI_NAV_ACTOR_ACTOR_H
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

struct ActorKindOperations;

void Actor_InitSpawnedActor(LevelActor *source, Dest *actor, const struct ActorKindOperations *operations);
#endif
