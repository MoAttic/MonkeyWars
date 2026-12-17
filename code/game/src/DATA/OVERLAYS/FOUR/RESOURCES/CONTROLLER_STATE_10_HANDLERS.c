#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_controller_state_dispatch_CEDA0_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_controllerState10HandlerWords, 4, 12)
".long 0x0000000A,addrLow_Nav_InitCarrierRoute,addrLow_Nav_FollowMarkerCarrierRoute\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_controllerState10HandlerWords[3] = {
    0x0000000A, (unsigned int)addrLow_Nav_InitCarrierRoute, (unsigned int)addrLow_Nav_FollowMarkerCarrierRoute,
};
#endif
#line 8
#endif
