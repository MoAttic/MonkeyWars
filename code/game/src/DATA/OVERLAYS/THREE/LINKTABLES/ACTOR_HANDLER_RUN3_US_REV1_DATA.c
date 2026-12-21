#include <stdint.h>
#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/ragewars_actor_handler_run_CE7F0_us_rev1.c */
#line 6
uintptr_t g_actorHandlerRun3_us_rev1[3] = {
    (uintptr_t)Nav_UpdateRouteIntermediateGoal, (uintptr_t)Nav_RebuildRequestedGoalRoute, (uintptr_t)Nav_CollectEnemyTargets,
};
#line 9
#endif
