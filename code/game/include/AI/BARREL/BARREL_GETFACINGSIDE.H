#ifndef AI_BARREL_BARREL_GETFACINGSIDE_H
#define AI_BARREL_BARREL_GETFACINGSIDE_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/VECTOR3.H"

void Barrel_FillAnchorTargetInfo(LevelActor *actor, Dest *tracker, CTargetInfo *targetInfo);
f32 Barrel_FindClearAimAngle(LevelActor *actor, CVector3 point, void *target, f32 distance);
s32 Barrel_GetFacingSide(LevelActor *self, void *unused, LevelActor *target, f32 cone);
#endif
