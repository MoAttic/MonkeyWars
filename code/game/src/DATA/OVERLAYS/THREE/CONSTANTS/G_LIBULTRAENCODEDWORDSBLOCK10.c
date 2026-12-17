#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: data/unresolved/800CCC44 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_LibultraEncodedWordsBlock10, 4, 12)
".long addrLow_Nav_CollectEnemyTargets,addrLow_Target_UpdateTargetSelection,addrLow_Nav_SelectPlayerState\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_LibultraEncodedWordsBlock10[3] = {
    (unsigned int)addrLow_Nav_CollectEnemyTargets, (unsigned int)addrLow_Target_UpdateTargetSelection, (unsigned int)addrLow_Nav_SelectPlayerState,
};
#endif
#line 9
#endif
