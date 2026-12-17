#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"

/* g_ConstantsEncodedHalfwords_Constants18.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CCBF2 */
unsigned short g_ConstantsEncodedHalfwords[1] = {
    0xED50,
};
#endif

/* NAVIGATION_CALLBACK_ADDRESS.CPP */
#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ConstantsEncodedWordsBlock19, 4, 12)
".long addrLow_Nav_RebuildRequestedGoalRoute,addrLow_Nav_CollectEnemyTargets,addrLow_Target_UpdateTargetSelection\n"
N64C_ASM_DATA_END);
#else
#line 13
unsigned int g_ConstantsEncodedWordsBlock19[3] = {
    (unsigned int)addrLow_Nav_RebuildRequestedGoalRoute, (unsigned int)addrLow_Nav_CollectEnemyTargets, (unsigned int)addrLow_Target_UpdateTargetSelection,
};
#endif
#line 16
#endif
