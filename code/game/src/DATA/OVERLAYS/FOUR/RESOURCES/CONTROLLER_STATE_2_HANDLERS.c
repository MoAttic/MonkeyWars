#include <stdint.h>
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_controller_state_dispatch_CECA0_us_rev1.c */
#line 5
uintptr_t g_controllerState2HandlerWords[3] = {
    0x00000002, (uintptr_t)Nav_InitRoamingWithJumps, (uintptr_t)Nav_UpdateRoamingWithJumps,
};
#line 8
#endif
