#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_controller_state_dispatch_CEC60_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_controllerState0HandlerWords, 4, 12)
".long 0x00000000,addrLow_Nav_ResetPatrolRouteSelection,addrLow_Nav_UpdatePatrolRoute\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_controllerState0HandlerWords[3] = {
    0x00000000, (unsigned int)addrLow_Nav_ResetPatrolRouteSelection, (unsigned int)addrLow_Nav_UpdatePatrolRoute,
};
#endif
#line 8
#endif
