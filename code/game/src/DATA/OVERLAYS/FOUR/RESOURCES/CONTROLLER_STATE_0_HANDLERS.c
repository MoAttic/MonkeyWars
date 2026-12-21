#include <stdint.h>
#include "TYPES.H"
#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_controller_state_dispatch_CEC60_us_rev1.c */
#line 5
uintptr_t g_controllerState0HandlerWords[3] = {
    0x00000000, (uintptr_t)Nav_ResetPatrolRouteSelection, (uintptr_t)Nav_UpdatePatrolRoute,
};
#line 8
#endif
