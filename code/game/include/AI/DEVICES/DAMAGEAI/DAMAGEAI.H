#ifndef AI_DEVICES_DAMAGEAI_DAMAGEAI_H
#define AI_DEVICES_DAMAGEAI_DAMAGEAI_H
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"

struct Dest;

void DamageAI_ActivateActor(LevelActor *actor, Dest *activationContext);
void DamageAI_ApplyHitEuropeanExtended(LevelActor *obj, struct Dest *health, CDamageInfo *hit);
void DamageAI_RequestCurrentActorState(LevelActor *actor, struct Dest *requestContext);
#endif
