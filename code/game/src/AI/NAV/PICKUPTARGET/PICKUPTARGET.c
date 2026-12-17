#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
#include "include_asm.h"
#include "COMMON/MEASURED_STORAGE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ROUTE_CHASE_RECORDS.H"
#include "COMMON/REC.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SELF.H"
#include "AI/NAV/PICKUPTARGET.H"

/* Selects the nodes of g_navigationGraph's list whose flagged record matches one of thirty ids: every match
   whose owner at 0x34 is active at 0x294 is selected through Nav_AddGoalNode, and when none was, every
   matching node is selected regardless of owner. Returns the number of selections. Written from its
   own assembly in the style of Nav_AddPickupCategoryCosts. */



extern CNavData g_navigationGraph; /* the navigation graph header (NAVIGATION_GRAPH.H) */
extern void *Portal_GetGraphPoint(void *, s32);
struct ObjNavAddGoalNode;
extern void Nav_AddGoalNode(struct ObjNavAddGoalNode *, int);







s32 Nav_AddPickupGoalsByObjectIds(s32 *ids) {
    s32 *base;
    NavigationSearchNodeView *node;
    void *record;
    s32 count;
    s32 i;

    base = (void *)&g_navigationGraph;
    count = 0;
#if __SIZEOF_POINTER__ > 4
    for (node = GUEST_GET(((NavigationSearchGraphView *)base)->nodes, NavigationSearchNodeView *); node != 0; node = GUEST_GET(node->next, NavigationSearchNodeView *)) {
#else
#line 44
    for (node = (NavigationSearchNodeView *)((NavigationSearchGraphView *)base)->nodes; node != 0; node = node->next) {
#endif
#line 45
        record = Portal_GetGraphPoint(base, node->key);
        if (navigation_point_flags((NavigationPoint *)record) & 1) {
            for (i = 0; i < 30; i++) {
#if __SIZEOF_POINTER__ > 4
                if (navigation_point_object_id((NavigationPoint *)record) == ids[i] && GUEST_GET_WORD(node->owner)!= 0
#else
#line 48
                if (navigation_point_object_id((NavigationPoint *)record) == ids[i] && node->owner != 0
#endif
#line 49
#if __SIZEOF_POINTER__ > 4
                    && (GUEST_GET(node->owner, NavigationNodeOwnerView *))->active != 0) {
#else
#line 49
                    && ((NavigationNodeOwnerView *)node->owner)->active != 0) {
#endif
#line 50
                    Nav_AddGoalNode(base, node->key);
                    count++;
                }
            }
        }
    }
    if (count == 0) {
#if __SIZEOF_POINTER__ > 4
        for (node = GUEST_GET(((NavigationSearchGraphView *)base)->nodes, NavigationSearchNodeView *); node != 0; node = GUEST_GET(node->next, NavigationSearchNodeView *)) {
#else
#line 57
        for (node = (NavigationSearchNodeView *)((NavigationSearchGraphView *)base)->nodes; node != 0; node = node->next) {
#endif
#line 58
            record = Portal_GetGraphPoint(base, node->key);
            if (navigation_point_flags((NavigationPoint *)record) & 1) {
                for (i = 0; i < 30; i++) {
                    if (navigation_point_object_id((NavigationPoint *)record) == ids[i]) {
                        Nav_AddGoalNode(base, node->key);
                        count++;
                    }
                }
            }
        }
    }
    return count;
}


extern void Portal_ResetSearchState(void *graph);

extern void Route_ClearGoalList(void *);

s32 Nav_AddPickupGoalsByObjectIds(s32 *ids);

extern void Route_SearchPathByKey(void *graph, s32 key);

extern void *Portal_FindSearchNode(void *, s32);

extern void Route_ReconstructSearchPath(void *, s32 *, s32);



extern short Playerai_GetWeaponClassId(Player *, s32);

s32 Nav_SelectCloseAttackPickupGoal(CloseAttackBrain *closeAttackBrain) {
    s32 data[30];
    s32 *cursor;
    s32 count;
    CNavData *global;
    s32 value;
    s32 current;
    NavigationSearchNode *entry;

    global = (CNavData *)&g_navigationGraph;
    Portal_ResetSearchState(global);
    Route_ClearGoalList(global);
    count = 29;
    cursor = &data[29];
    do {
        *cursor = 0;
        count--;
        cursor--;
    } while (count >= 0);
    data[0] = 3031;
    if (Nav_AddPickupGoalsByObjectIds(data) == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(closeAttackBrain->routeObject, 0);
#else
#line 110
        closeAttackBrain->routeObject = 0;
#endif
#line 111
        closeAttackBrain->routeState = -1;
        return 1;
    }
    value = -1;
    global->result = value;
    Route_SearchPathByKey(global, closeAttackBrain->route);
    current = global->result;
    if (current != value) {
        entry = Portal_FindSearchNode(global, current);
        closeAttackBrain->destination = global->result;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(closeAttackBrain->routeObject, GUEST_GET_WORD(entry->object));
#else
#line 121
        closeAttackBrain->routeObject = entry->object;
#endif
#line 122
        Route_ReconstructSearchPath(global, &closeAttackBrain->routeNodes[0], 4);
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(closeAttackBrain->routeObject, 0);
#else
#line 124
        closeAttackBrain->routeObject = 0;
#endif
#line 125
        closeAttackBrain->routeState = current;
    }
    return 1;
}

s32 Nav_SelectChaseObjectGoal(void *controller) {
    s32 data[30];
    s32 *cursor;
    s32 count;
    char *global;
    s32 value;
    s32 current;

    global = (void *)&g_navigationGraph;
    Portal_ResetSearchState(global);
    Route_ClearGoalList(global);
    count = 29;
    cursor = &data[29];
    do {
        *cursor = 0;
        count--;
        cursor--;
    } while (count >= 0);
    data[0] = 1619;
    if (Nav_AddPickupGoalsByObjectIds(data) == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(((RouteChaseBot *)controller)->target, 0);
#else
#line 150
        ((RouteChaseBot *)controller)->target = 0;
#endif
#line 151
        ((RouteChaseBot *)controller)->targetId = -1;
        return 1;
    }
    value = -1;
    ((CNavData *)global)->result = value;
    Route_SearchPathByKey(global, ((RouteChaseBot *)controller)->node);
    current = ((CNavData *)global)->result;
    if (current != value) {
        ((RouteChaseBot *)controller)->goal = current;
        Route_ReconstructSearchPath(global, &((AiController *)controller)->queue[0], 4);
    }
    return 1;
}

s32 Nav_SelectStationaryObjectGoal(AiController *controller) {
    CNavData *global;
    CNavData *scanbase;
    NavigationSearchNode *node;
    NavigationPoint *result;
    s32 count;
    s32 type;
    s32 value;
    s32 current;

    global = (CNavData *)&g_navigationGraph;
    Portal_ResetSearchState(global);
    Route_ClearGoalList(global);
    count = 0;
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(g_pickupNavigationGoalList, void *);
#else
#line 179
    node = g_pickupNavigationGoalList;
#endif
    scanbase = global;
    if (node != 0) {
        type = 1614;
        do {
            result = Portal_GetGraphPoint(scanbase, node->key);
            if ((navigation_point_flags(result) & 1) &&
                navigation_point_object_id(result) == type &&
#if __SIZEOF_POINTER__ > 4
                ((ActorMotionState *)GUEST_GET(node->object, struct Player *)->motion)->mode == 0) {
#else
#line 187
                ((ActorMotionState *)node->object->motion)->mode == 0) {
#endif
#line 188
                Nav_AddGoalNode(scanbase, node->key);
                count += 1;
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, NavigationSearchNode *);
#else
#line 191
            node = node->next;
#endif
#line 192
        } while (node != 0);
    }
    if (count == 0) {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(controller->routeObject, 0);
#else
#line 195
        controller->routeObject = 0;
#endif
#line 196
        controller->routeState = -1;
        return 1;
    }
    value = -1;
    global->result = value;
    Route_SearchPathByKey(global, controller->current);
    current = global->result;
    if (current != value) {
        controller->mode = current;
        Route_ReconstructSearchPath(global, &controller->queue, 4);
    }
    return 1;
}

/** Return whether objectId is within the range [0x6BA, 0x6BC). */
s32 Nav_IsPickupObjectInPairCategory(s32 objectId) {
    if (objectId < 1724) {
        if (objectId >= 1722) {
            return 1;
        }
    }
    return 0;
}

/** Return whether objectId is within the range [0xBC4, 0xBCA). */
s32 Nav_IsPickupObjectInSixEntryCategory(s32 objectId) {
    if (objectId < 3018) {
        if (objectId >= 3012) {
            return 1;
        }
    }
    return 0;
}

/** Return the empty result used by callers at VRAM 0x8020F59C. */
int Nav_PickupGoalReturnZero(void) {
    return 0;
}

s32 Nav_GetWeaponPickupGoalClass(void **pickupHandle) {
    s32 weaponClassIdResult;
    void *pickupObject;

#if __SIZEOF_POINTER__ > 4
    pickupObject = GUEST_GET(*(N64cGuestPtr *)pickupHandle, void *);
#else
    pickupObject = *pickupHandle;
#endif
    weaponClassIdResult = Playerai_GetWeaponClassId(pickupObject, (s32) ((struct PlayerWeaponClassView *)(pickupObject))->value);
    switch (weaponClassIdResult) {
        case 0:
            return 5;
        case 1:
            return 6;
        case 2:
            return 7;
        default:
            return 4;
    }
}

s32 Nav_AddInactiveObjectGoals(void) {
    s32 *base;
    NavigationSearchNode *node;
    void *result;
    s32 count;

    base = (void *)&g_navigationGraph;
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(((CNavData *)base)->nodes, NavigationSearchNode *);
#else
#line 260
    node = ((CNavData *)base)->nodes;
#endif
#line 261
    count = 0;
    if (node != 0) {
        do {
            result = Portal_GetGraphPoint(base, node->key);
            if ((navigation_point_flags((NavigationPoint *)result) & 1) &&
                navigation_point_object_id((NavigationPoint *)result) == 1614 &&
#if __SIZEOF_POINTER__ > 4
                (s8)(GUEST_GET(node->object, LevelActor *))->pad1A4 == 0) {
#else
#line 267
                (s8)((LevelActor *)node->object)->pad1A4 == 0) {
#endif
#line 268
                Nav_AddGoalNode(base, node->key);
                count += 1;
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, NavigationSearchNode *);
#else
#line 271
            node = node->next;
#endif
#line 272
        } while (node != 0);
    }
    return count;
}

#if defined(VERSION_DE)
unsigned int func_8020F6B8_de_padding_102B8[2] = {
    0x0ED090B3, 0x68328E00,
};
#endif
