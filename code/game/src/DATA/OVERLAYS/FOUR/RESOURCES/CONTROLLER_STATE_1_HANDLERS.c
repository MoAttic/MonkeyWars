#include <stdint.h>
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_controller_state_dispatch_CEC80_us_rev1.c */
#line 5
uintptr_t g_controllerState1HandlerWords[3] = {
    0x00000001, (uintptr_t)Nav_ResetTargetFollowStateDe, (uintptr_t)Nav_UpdateTargetRouteFollow,
};
#line 8
#endif
