#include <stdint.h>
#include "DATA/ACTION_CALLBACKS/BREAKABLE_PROXIMITY_AND_HEALTH_CALLBACK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CD4C4_unclaimed_CE0F0_unclaimed_CE104_unclaimed_CE10C */
#line 5
uintptr_t g_ActorStateAnimationFragmentEncodedWords[3] = {
    (uintptr_t)Action_UpdateBreakableProximity, 0x801043D8, (uintptr_t)Actionai_UpdateHealthFlag,
};
#line 8

/* ROM-grounded data: src/rw_actor_state_animation_CE118_us_rev1.c */
unsigned int g_overlayThreeActorStateAnimationFragment10[3] = {
    0x3F800000, 0x00000000, 0x00000000,
};
#endif
