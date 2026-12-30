#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "include_asm.h"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "TYPES.H"
#include "AI/NAV/PICKUPTARGET.H"
#include "AI/NAV/SEARCH_NODE_STATE.H"
#include "AI/NAV/ROUTECOST/ROUTECOST.H"

extern s32 Route_GetRouteRelation(void *relationTable, s32 sourceNode, s32 destinationNode);

extern s32 Portal_SearchRelatedGoalPath(void *obj, s32 key, s32 requested, void *owner);

/** Reset the float field of each occupied player slot's table entry to the default value. */


extern void *Portal_FindSearchNode(void *, s32);
extern CNavData g_navigationGraph;

extern void *Portal_GetGraphPoint(void *, s32);

s32 Nav_UpdateRouteIntermediateGoal(AiController *owner) {
    s32 *base;

    base = (s32 *)&g_navigationGraph;
    if (base != 0) {
        if (owner->fallback == -1) {
            return 1;
        }
        if (owner->current == owner->fallback) {
            return 1;
        }
        if (Route_GetRouteRelation(base, owner->current, owner->fallback) == 0) {
            owner->mode = Portal_SearchRelatedGoalPath(base, owner->current, owner->fallback, owner);
        }
    }
    return 1;
}

void Nav_SetLinkedActorNodeCosts(char *actor) {
    CNavData *table = &g_navigationGraph;
    int i;
    float value;

    if (table != 0) {
        value = g_linkedActorNodeDefaultCost;
        for (i = 0; i < AI_CANDIDATE_SLOTS; i++) {
            LevelActor *a = ((AiController *)(void *)actor)->candidates[i];
            if (a) {
                SharedPlayer *player = a->behavior.animation;
                AiController *other = player->aiController;
                NavigationSearchNode *node = Portal_FindSearchNode(table, other->current);
                node->extra = value;
#line 51
            }
        }
    }
}

void Nav_AccumulateNodeTickCosts(void) {
    NavigationSearchNode *node;
    f32 k;

    node = ((void *)(g_navigationGraph.nodes));
    if (node != 0) {
        k = g_navigationNodeTickCostScale;
        do {
            node->extra =
                node->extra +
                (f32) (node->ticks * 30) * k;
            node = ((NavigationSearchNode *)(node->next));
#line 68
        } while (node != 0);
    }
}
int Nav_IsSearchNodeOpen(void *navigationSearchNode) {
    NavigationSearchNode *node = navigationSearchNode;
    return node->open == 1;
}

void Nav_AddPickupCategoryCosts(void) {
    CNavData *base;
    NavigationSearchNode *node;
    NavigationPoint *result;
    f32 addVal;
    u16 objectId;

    base = &g_navigationGraph;
    node = ((NavigationSearchNode *)(base->nodes));
#line 85
    if (node != 0) {
        addVal = g_pickupCategoryNodeCost;
        do {
            result = Portal_GetGraphPoint(base, node->key);
            if ((u32)navigation_point_flags(result) & 1U) {
                objectId = navigation_point_object_id(result);
                if (Nav_IsPickupObjectInPairCategory(objectId) != 0 || Nav_IsPickupObjectInSixEntryCategory(navigation_point_object_id(result)) != 0) {
                    node->extra = node->extra + addVal;
                }
            }
            node = ((NavigationSearchNode *)(node->next));
#line 96
        } while (node != 0);
    }
}


#if defined(VERSION_EU_X)
unsigned int func_8020EF74_eu_x_padding_FB74[3] = {
    0x1C400025, 0x00000000, 0x0C09D14D,
};
#endif

#if defined(VERSION_EU)
unsigned int func_8020EF74_eu_padding_FB74[3] = {
    0x0C0829F4, 0x00452821, 0x08082800,
};
#endif

#if defined(VERSION_US)
const unsigned int k_RoutecostEncodedWords[2] = {
    0x14000000, 0x00000E43,
};
#endif
