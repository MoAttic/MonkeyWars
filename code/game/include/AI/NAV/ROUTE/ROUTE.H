#ifndef AI_NAV_ROUTE_ROUTE_H
#define AI_NAV_ROUTE_ROUTE_H
#include "TYPES.H"

void Route_SearchSingleGoalPath(void *graph, s32 startKey, s32 goalKey);
void Route_ReconstructSearchPath(void *cNavData, s32 *output, s32 count);
#endif
