#include <stdint.h>
#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
#line 5
uintptr_t k_ActorHandlerRun1UsRev1EncodedWords[20] = {
    (uintptr_t)Nav_CollectEnemyTargets, (uintptr_t)Target_UpdateTargetSelection, (uintptr_t)Wheel_AdvanceWheelProbe, (uintptr_t)Nav_RefineBallisticAim, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
#line 10

/* ROM-grounded data: src/ragewars_actor_handler_run_CE7A0_us_rev1.c */
#line 12
uintptr_t g_actorHandlerRun1_us_rev1[2] = {
    (uintptr_t)Nav_RebuildRequestedGoalRoute, (uintptr_t)Nav_CollectEnemyTargets,
};
#line 15
#endif
