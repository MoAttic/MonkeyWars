#ifndef AI_PLAYER_PLAYERAI_COMPUTEAIMROTATION_H
#define AI_PLAYER_PLAYERAI_COMPUTEAIMROTATION_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/VECTOR3.H"

s32 Playerai_CanLockTarget(SharedPlayer *attacker, LevelActor *target);
CQuatern Playerai_ComputeAimRotation(SharedPlayer *player, SharedPlayer **target, CVector3 *targetPosition);
#endif
