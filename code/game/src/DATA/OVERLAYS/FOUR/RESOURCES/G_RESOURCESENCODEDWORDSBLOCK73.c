#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ResourcesEncodedWordsBlock73, 4, 16)
".long addrLow_Nav_SelectStationaryObjectGoal,addrLow_Nav_RebuildRequestedGoalRoute,addrLow_Nav_CollectEnemyTargets,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_ResourcesEncodedWordsBlock73[4] = {
    (unsigned int)addrLow_Nav_SelectStationaryObjectGoal, (unsigned int)addrLow_Nav_RebuildRequestedGoalRoute, (unsigned int)addrLow_Nav_CollectEnemyTargets, 0x00000000,
};
#endif
#line 8
#endif
