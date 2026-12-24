#ifndef WEAPONS_BARREL_UPDATETRACKGOALS_H
#define WEAPONS_BARREL_UPDATETRACKGOALS_H
#include "COMMON/FIELD_VEC_B0.H"
#include "COMMON/LEVEL_ACTOR.H"
void Barrel_UpdateTrackGoals(LevelActor *actor, struct Dest *tracker, CTargetInfo *targetInfos, s32 updateTrackedTarget, s32 updateAnchorTarget);
#endif
