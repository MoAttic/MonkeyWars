#ifndef AI_WEAPONAI_WEAPONAI_UPDATEANIMATEDFIRINGMODE_H
#define AI_WEAPONAI_WEAPONAI_UPDATEANIMATEDFIRINGMODE_H
#include "COMMON/LEVEL_ACTOR.H"

struct Dest;

void Weaponai_SettleSpinToThirdTurn(LevelActor *actor, struct Dest *fireState);
void Weaponai_UpdateAnimatedFiringMode(LevelActor *actor, struct Dest *fireState);
void Weaponai_UpdateSpinAndRepeatCue(LevelActor *actor, struct Dest *attack);
#endif
