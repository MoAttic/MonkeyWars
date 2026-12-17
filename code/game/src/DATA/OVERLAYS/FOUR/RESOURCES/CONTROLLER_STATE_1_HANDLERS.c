#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_controller_state_dispatch_CEC80_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_controllerState1HandlerWords, 4, 12)
".long 0x00000001,addrLow_Nav_ResetTargetFollowStateDe,addrLow_Nav_UpdateTargetRouteFollow\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_controllerState1HandlerWords[3] = {
    0x00000001, (unsigned int)addrLow_Nav_ResetTargetFollowStateDe, (unsigned int)addrLow_Nav_UpdateTargetRouteFollow,
};
#endif
#line 8
#endif
