#include "COMMON/BRAIN.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "include_asm.h"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "AI/NAV/NAV_SETPICKUPGOALWEIGHTS.H"
#include "AI/NAV/CROWD.H"
#include "AI/NAV/STALL.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "AI/NAV/PICKUPGOAL/PICKUPGOAL.H"

/* 8020EAE0.CPP */
/* Commits a pending selection to the controller g_navigationGraph: returns at once when nothing is
   requested at 0xC, the request is already active at 0x4, or it continues the committed request at
   0x28 through valid links at 0x14 and 0x18 that are already current or that Portal_FindLinkIndex joins;
   otherwise it resets the controller, runs the pending release passes flagged at 0x2F4, 0x2F8 and
   0x2FC, rebuilds through Nav_SetPickupGoalWeights, loads the request, clears the controller's link word,
   reselects the active entry, copies the four link words from 0x14 and records the request as
   committed. A request no link leads to is dropped: the route stays empty and nothing is committed, and a
   roaming controller stands down on its current node so its next think picks another goal. Always returns 1. */

extern CNavData g_navigationGraph; /* the navigation graph header (NAVIGATION_GRAPH.H) */
extern s32 Portal_FindLinkIndex(CNavData *, s32, s32);
extern void Portal_ResetSearchState(s32 *);
extern void Nav_SetLinkedActorNodeCosts(void *);
extern void Nav_AccumulateNodeTickCosts(void);
extern void Nav_AddPickupCategoryCosts(void);
extern void Route_ClearGoalList(s32 *);
extern void Nav_AddGoalNode(s32 *, s32);
extern void Route_SearchPathByKey(s32 *, s32);
extern void Route_ReconstructSearchPath(void *, s32 *, s32);

s32 Nav_RebuildRequestedGoalRoute(void *controller) {
    s32 *base;
    s32 requested;
    s32 current;
    s32 link;

    base = (void *)&g_navigationGraph;
    if (base == 0) {
        return 1;
    }
    requested = ((AiController *)controller)->mode;
    if (requested == -1) {
        return 1;
    }
    current = ((AiController *)controller)->current;
    if (current == requested) {
        return 1;
    }
    if (((AiController *)controller)->routeGoal == requested) {
        link = ((AiController *)controller)->queue[0];
        if (link != -1 && ((AiController *)controller)->queue[1] != -1) {
            if (current == link) {
                return 1;
            }
            if (Portal_FindLinkIndex(&g_navigationGraph, current, link) != -1) {
                return 1;
            }
        }
    }
    Portal_ResetSearchState(base);
    if (((AiController *)controller)->behaviorStateWordA != 0) {
        Nav_SetLinkedActorNodeCosts(controller);
    }
    if (((AiController *)controller)->behaviorStateWordB != 0) {
        Nav_AccumulateNodeTickCosts();
    }
    if (((AiController *)controller)->behaviorResetFlag != 0) {
        Nav_AddPickupCategoryCosts();
    }
    Nav_SetPickupGoalWeights(controller);
    Nav_AddStalledLinkCost(controller);
    Nav_AddCrowdCosts(controller);
    Route_ClearGoalList(base);
    Nav_AddGoalNode(base, ((AiController *)controller)->mode);
    Route_SearchPathByKey(base, ((AiController *)controller)->current);
    Route_ReconstructSearchPath(base, &((AiController *)controller)->queue[0], 4);
    ((AiController *)controller)->node1BC = 0;
    ((AiController *)controller)->word1C0 = -1;
    if (g_navigationGraph.result == -1) {
        ((AiController *)controller)->routeGoal = -1;
        if (((AiController *)controller)->goal == requested) {
            ((AiController *)controller)->goal = current;
            ((AiController *)controller)->mode = current;
        }
        return 1;
    }
    ((AiController *)controller)->routeGoal = ((AiController *)controller)->mode;
    return 1;
}

extern s32 Portal_FindNearestPointIndex(s32 *, void *);
extern void *Portal_FindSearchNode(void *, s32);
/* Finds the nav node of obj and stores weight as its goal weight (+0x18). */
#define navigationNodeOf(graph, obj, out) do { (out) = Portal_FindSearchNode((graph), Portal_FindNearestPointIndex((graph), (obj))); } while (0)
#define navigationSetGoalWeight(graph, obj, weight) do { u8 *node_; navigationNodeOf(graph, obj, node_); ((NavigationSearchNode *)(void *)node_)->extra = (weight); } while (0)
void Nav_SetPickupGoalWeights(void *arg) {
    s32 *ctrl = (void *)&g_navigationGraph;
    u8 *node;
    u8 *link;
    s32 i;
    struct EffectSystem *effects = (struct EffectSystem *)&g_world.batchSlotPool;
    if (ctrl == 0) {
        return;
    }
    for (i = 0; i < 3; i++) {
        for (node = effects->lists[i].head; node != 0; node = ((u8 *)(((Shared_Particle *)(void *)node)->next))) {
#line 98
            switch (((Shared_Particle *)(void *)node)->inst.type) {
            case 1054:
                link = ((u8 *)(((Shared_Particle *)(void *)node)->owner));
#line 101
                const bool player = link != 0 && *link == 1 && ((u32)((LevelActor *)(void *)link)->flags & 0x300000U) != 0U;
                if (!player || link == ((u8 *)(*(void **)arg))) {
                    break;
                }
                [[fallthrough]];
            case 1026:
            case 1028:
            case 1035:
            case 1039:
                navigationSetGoalWeight(ctrl, &((Shared_Particle *)(void *)node)->inst.pos, 51200.0f);
                break;
            default:
                break;
            }
        }
    }
}

/* 800C6E84_11.CPP */
/* ROM-grounded data: src/Nav_SetLinkedActorNodeCostsConstantWords_us_rev1.c */
const float g_Nav_SetLinkedActorNodeCostsConstantWords_us_rev1[1] = {
    51200.0f,
};

/* ROM-grounded data: src/Nav_AccumulateNodeTickCostsConstantWords.c */
const float g_Nav_AccumulateNodeTickCostsConstantWords[1] = {
    10.24f,
};

/* ROM-grounded data: src/Nav_AddPickupCategoryCostsConstantWords.c */
const float g_Nav_AddPickupCategoryCostsConstantWords[1] = {
    -614.39996f,
};
