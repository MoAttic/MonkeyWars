#ifndef AI_WEAPONAI_WEAPONAI_UPDATEHELDFIRE_H
#define AI_WEAPONAI_WEAPONAI_UPDATEHELDFIRE_H
#include "COMMON/LEVEL_ACTOR.H"

struct Dest;

void Weaponai_UpdateForceMarkerTrigger(LevelActor *actor, struct Dest *attack);
void Weaponai_UpdateHeldFire(LevelActor *actor, struct Dest *attack);
#endif
