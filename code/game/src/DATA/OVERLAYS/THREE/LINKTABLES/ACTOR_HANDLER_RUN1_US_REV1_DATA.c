#include "DATA/OVL1_C/NAVIGATION_CALLBACK_ADDRESS.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(k_ActorHandlerRun1UsRev1EncodedWords, 4, 80)
".long addrLow_Nav_CollectEnemyTargets,addrLow_Target_UpdateTargetSelection,addrLow_Wheel_AdvanceWheelProbe,addrLow_Nav_RefineBallisticAim,0x00000000,0x00000000,0x00000000,0x00000000\n"
".long 0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000\n"
".long 0x00000000,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int k_ActorHandlerRun1UsRev1EncodedWords[20] = {
    (unsigned int)addrLow_Nav_CollectEnemyTargets, (unsigned int)addrLow_Target_UpdateTargetSelection, (unsigned int)addrLow_Wheel_AdvanceWheelProbe, (unsigned int)addrLow_Nav_RefineBallisticAim, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 10

/* ROM-grounded data: src/ragewars_actor_handler_run_CE7A0_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_actorHandlerRun1_us_rev1, 4, 8)
".long addrLow_Nav_RebuildRequestedGoalRoute,addrLow_Nav_CollectEnemyTargets\n"
N64C_ASM_DATA_END);
#else
#line 12
unsigned int g_actorHandlerRun1_us_rev1[2] = {
    (unsigned int)addrLow_Nav_RebuildRequestedGoalRoute, (unsigned int)addrLow_Nav_CollectEnemyTargets,
};
#endif
#line 15
#endif
