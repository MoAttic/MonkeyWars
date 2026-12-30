#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "AI/SHARED_PICKUPGOALNODE.H"
#include "AI/NAV/CROWD.H"
#include "AI/NAV/NAV_SELECTPICKUPGOAL.H"
#include "AI/NAV/NAV_SELECTPICKUPGOALEU.H"

/* 8020EAE0_4.CPP */
s32 Nav_SelectPickupGoal(AiController *controller) {
    s32 buffer[30];
    s32 count;
    NavigationSearchNode *record;
    CNavData *base;
    s32 sel;
    s32 *key;

    if (controller->routeObject == 0) {
        base = &g_navigationGraph;
        for (count = 29; count >= 0; count--) {
            buffer[count] = 0;
        }

        switch (controller->routeState) {
        case 0:
            buffer[0] = 3014;
            buffer[1] = 3015;
            buffer[2] = 3012;
            buffer[3] = 3013;
            buffer[4] = 3016;
            buffer[5] = 3017;
            buffer[6] = 1722;
            buffer[7] = 1723;
            break;
        case 1:
            buffer[0] = 1722;
            buffer[1] = 1723;
            break;
        case 2:
            buffer[0] = 1722;
            break;
        case 3:
            buffer[0] = 1723;
            break;
        case 4:
            buffer[0] = 3014;
            buffer[1] = 3015;
            buffer[2] = 3012;
            buffer[3] = 3013;
            buffer[4] = 3016;
            buffer[5] = 3017;
            break;
        case 5:
            buffer[0] = 3014;
            buffer[1] = 3015;
            break;
        case 6:
            buffer[0] = 3012;
            buffer[1] = 3013;
            break;
        case 7:
            buffer[0] = 3016;
            buffer[1] = 3017;
            break;
        default:
            break;
        }

        if (buffer[0] != 0) {
            Portal_ResetSearchState(base);
            Route_ClearGoalList(base);

            key = &controller->current;
            if (Nav_AddPickupGoalsByObjectIds(buffer) == 0) {
                controller->routeObject = 0;
                controller->routeState = -1;
                return 1;
            }

            base->result = -1;
            Nav_AddCrowdCosts(controller);
            Route_SearchPathByKey(base, *key);

            sel = base->result;
            if (sel != -1) {
                record = Portal_FindSearchNode(base, sel);
                controller->mode = base->result;
                controller->routeObject = record->object;
                Route_ReconstructSearchPath(base, controller->queue, 4);
                return 1;
            }
            controller->routeObject = 0;
            controller->routeState = sel;
        } else {
            controller->routeObject = 0;
            controller->routeState = -1;
        }
    }

    return 1;
}

/* 8020EAE0_5.CPP */
