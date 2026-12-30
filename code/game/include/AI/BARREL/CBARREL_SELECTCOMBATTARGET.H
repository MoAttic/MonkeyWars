#ifndef AI_BARREL_CBARREL_SELECTCOMBATTARGET_H
#define AI_BARREL_CBARREL_SELECTCOMBATTARGET_H
#include "TYPES.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

s32 Cbarrel_IsTargetInViewCone(LevelActor *viewer, LevelActor *target, f32 range, f32 across, f32 up);
LevelActor *Cbarrel_SelectCombatTarget(LevelActor *actor, Dest *tracker, s32 lineOfSight, s32 combat);
s32 Cbarrel_UpdateTrackerAim(LevelActor *actor, Dest *tracker, LevelActor *candidate);
#endif
