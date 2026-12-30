#ifndef WEAPONS_CBARREL_RESOLVETRACKGOAL_H
#define WEAPONS_CBARREL_RESOLVETRACKGOAL_H
#include "COMMON/FIELD_VEC_B0.H"
extern float g_trackGoalTargetHeightFactor;
extern float k_barrelKindTwoApproachPadding;
extern float k_barrelClearAimSearchRange;
extern const float g_goalBesideActorClearance;

#include "COMMON/LEVEL_ACTOR.H"
struct Dest;
void Cbarrel_ResolveTrackGoal(LevelActor *actor, struct Dest *tracker, CTargetInfo *out);
#endif
