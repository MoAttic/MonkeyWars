#ifndef AI_NAV_POINTS_POINTS_H
#define AI_NAV_POINTS_POINTS_H
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"

s32 Nav_ComputeScaledPointCentroid(AiController *obj);
int Nav_FindSpecialLinkedCandidate(AiController *obj);
#endif
