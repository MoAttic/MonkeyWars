#include "PORT/STORAGE_VIEW.H"
#include "PORT/PTR_OPS.H"
#line 1
#ifndef AI_SHARED_PICKUPGOALNODE_H
#define AI_SHARED_PICKUPGOALNODE_H
struct NavigationSearchGraphView;
#ifndef AI_PICKUP_GOAL_SEARCH_DECLARATIONS_H
#define AI_PICKUP_GOAL_SEARCH_DECLARATIONS_H
#include "TYPES.H"
typedef struct Shared_PickupGoalNode Shared_PickupGoalNode;
struct Shared_PickupGoalNode {
    s32 id;
    u32 reservedElements[3];
    void *next;
#line 12
    f32 radius;
    u32 reservedElements1[7];
    s32 goal;
};

#include "COMMON/RUNTIME_DECLARATIONS.H"

extern struct CNavData_t g_navigationGraph;
#define g_navigationGraph STORAGE_VIEW(g_navigationGraph, PickupGoalNodeList)

extern void Portal_ResetSearchState(struct NavigationSearchGraphView *graph);
extern void Route_ClearGoalList(PickupGoalNodeList *list);
extern s32 Nav_AddPickupGoalsByObjectIds(s32 *ids);
extern void Route_SearchPathByKey(PickupGoalNodeList *list, s32 key);
extern void *Portal_FindSearchNode(void *, s32);
extern void Route_ReconstructSearchPath(void *, s32 *, s32);


#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
