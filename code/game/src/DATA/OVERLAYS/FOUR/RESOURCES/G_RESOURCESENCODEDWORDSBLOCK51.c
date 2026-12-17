#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/ragewars_actor_handler_run_CEBB0_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ResourcesEncodedWordsBlock51, 4, 8)
".long addrLow_Nav_RebuildRequestedGoalRoute,addrLow_Nav_CollectEnemyTargets\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_ResourcesEncodedWordsBlock51[2] = {
    (unsigned int)addrLow_Nav_RebuildRequestedGoalRoute, (unsigned int)addrLow_Nav_CollectEnemyTargets,
};
#endif
#line 8
#endif
