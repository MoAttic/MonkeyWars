#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/PTR_OPS.H"
#line 1
#ifndef AI_SHARED_PICKUPGOALNODE_H
#define AI_SHARED_PICKUPGOALNODE_H
#ifndef AI_PICKUP_GOAL_SEARCH_DECLARATIONS_H
#define AI_PICKUP_GOAL_SEARCH_DECLARATIONS_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/NAVIGATION_GRAPH.H"


extern void Portal_ResetSearchState(CNavData *graph);
extern void Route_ClearGoalList(CNavData *list);
extern s32 Nav_AddPickupGoalsByObjectIds(s32 *ids);
extern void Route_SearchPathByKey(CNavData *list, s32 key);
extern void *Portal_FindSearchNode(void *, s32);
extern void Route_ReconstructSearchPath(void *, s32 *, s32);


#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
