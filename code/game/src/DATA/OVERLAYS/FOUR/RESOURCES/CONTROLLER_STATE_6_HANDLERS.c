#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_controller_state_dispatch_CED20_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_controllerState6HandlerWords, 4, 12)
".long 0x00000006,addrLow_Nav_InitCombatTargetApproach,addrLow_Nav_ApproachCombatTargetAlongRoute\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_controllerState6HandlerWords[3] = {
    0x00000006, (unsigned int)addrLow_Nav_InitCombatTargetApproach, (unsigned int)addrLow_Nav_ApproachCombatTargetAlongRoute,
};
#endif
#line 8
#endif
