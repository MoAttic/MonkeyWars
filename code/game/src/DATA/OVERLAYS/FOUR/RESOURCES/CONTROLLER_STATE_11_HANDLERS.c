#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_controller_state_dispatch_CEDC0_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_controllerState11HandlerWords, 4, 12)
".long 0x0000000B,addrLow_Nav_InitTimedJumpRoute,addrLow_Nav_UpdateTransientJumpRoute\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_controllerState11HandlerWords[3] = {
    0x0000000B, (unsigned int)addrLow_Nav_InitTimedJumpRoute, (unsigned int)addrLow_Nav_UpdateTransientJumpRoute,
};
#endif
#line 8
#endif
