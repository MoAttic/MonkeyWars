#ifndef AI_BARREL_BARREL_SPAWNACTOREFFECT_H
#define AI_BARREL_BARREL_SPAWNACTOREFFECT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/LEVEL_ACTOR.H"

void Barrel_ComputeTargetOffset(SharedPlayer *player, Dest *motionState, CAIMovementInfo *result);
f32 Barrel_UpdateActorController(LevelActor *src, Dest *dst, f32 frameStep);
#endif
