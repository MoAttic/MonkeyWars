#ifndef AI_WEAPONAI_WEAPON_UPDATEALTERNATEFIRE_H
#define AI_WEAPONAI_WEAPON_UPDATEALTERNATEFIRE_H
#include "TYPES.H"

struct LevelActor;
struct Dest;

s32 Weaponai_TryRequestFiringState(void *actor, void *attack);
void Weaponai_UpdateAlternateFire(struct LevelActor *actor, struct Dest *attack);
#endif
