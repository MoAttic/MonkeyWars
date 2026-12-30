#ifndef AI_PLAYER_PLAYERAI_PROBECOLLISIONADJUSTEDPOSITION_H
#define AI_PLAYER_PLAYERAI_PROBECOLLISIONADJUSTEDPOSITION_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/VECTOR3.H"

s32 Playerai_HasWeaponClassType(SharedPlayer *player, s32 weaponId, s32 classType);
s32 Playerai_ProbeCollisionAdjustedPosition(LevelActor *actor, CVector3 *position);
void Playerai_ResetControllerMotion(void *player);
#endif
