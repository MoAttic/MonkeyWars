#ifndef AI_DEVICES_SPAWNAI_SPAWNAI_H
#define AI_DEVICES_SPAWNAI_SPAWNAI_H
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

struct Dest;

void SpawnAI_DispatchSpawnChoice(LevelActor *object, Dest *owner);
void SpawnAI_InitializeActionDelay(LevelActor *actor, struct Dest *action);
#endif
