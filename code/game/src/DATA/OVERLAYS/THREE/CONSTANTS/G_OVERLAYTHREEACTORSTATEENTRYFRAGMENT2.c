#include <stdint.h>
#include "DATA/ACTION_CALLBACKS/BREAKABLE_HIT_CALLBACK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_entry_CE210_us_rev1.c */
#line 5
uintptr_t g_overlayThreeActorStateEntryFragment2[3] = {
    0x00000001, (uintptr_t)Action_DeactivateBreakable, (uintptr_t)Action_ResolveBreakableHit,
};
#line 8
#endif
