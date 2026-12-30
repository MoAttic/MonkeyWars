#ifndef AI_WEAPONAI_WEAPONAI_UPDATESPINANDALTERNATEFIRE_H
#define AI_WEAPONAI_WEAPONAI_UPDATESPINANDALTERNATEFIRE_H
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

struct LevelActor;
struct Dest;

void Weaponai_SelectReleasedFireState(struct LevelActor *actor, struct Dest *stateController);
void Weaponai_UpdateChargeAndRepeatCue(LevelActor *actor, Dest *attack);
void Weaponai_UpdateSpinAndAlternateFire(LevelActor *actor, struct Dest *fire);
#endif
