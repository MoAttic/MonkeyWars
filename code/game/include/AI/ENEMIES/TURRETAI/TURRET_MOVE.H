#ifndef AI_ENEMIES_TURRETAI_TURRET_MOVE_H
#define AI_ENEMIES_TURRETAI_TURRET_MOVE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/LEVEL_ACTOR.H"

void AI_DynTurretGetTargetInfo(SharedPlayer *player, Dest *rider, CTargetInfo *result);
void Turret_Move(LevelActor *owner, Dest *rider, s32 mode, SharedPlayer *target);
#endif
