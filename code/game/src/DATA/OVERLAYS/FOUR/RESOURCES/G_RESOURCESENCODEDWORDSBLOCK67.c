#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ResourcesEncodedWordsBlock67, 4, 12)
".long addrLow_Nav_SelectCloseAttackPickupGoal,addrLow_Nav_RebuildRequestedGoalRoute,addrLow_Nav_CollectEnemyTargets\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_ResourcesEncodedWordsBlock67[3] = {
    (unsigned int)addrLow_Nav_SelectCloseAttackPickupGoal, (unsigned int)addrLow_Nav_RebuildRequestedGoalRoute, (unsigned int)addrLow_Nav_CollectEnemyTargets,
};
#endif
#line 8
#endif
