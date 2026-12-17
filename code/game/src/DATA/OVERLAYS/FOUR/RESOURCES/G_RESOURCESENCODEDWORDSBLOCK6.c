#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/ragewars_actor_handler_run_CEAC0_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ResourcesEncodedWordsBlock6, 4, 12)
".long addrLow_Nav_SelectChaseObjectGoal,addrLow_Nav_RebuildRequestedGoalRoute,addrLow_Nav_CollectEnemyTargets\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_ResourcesEncodedWordsBlock6[3] = {
    (unsigned int)addrLow_Nav_SelectChaseObjectGoal, (unsigned int)addrLow_Nav_RebuildRequestedGoalRoute, (unsigned int)addrLow_Nav_CollectEnemyTargets,
};
#endif
#line 9
#endif
