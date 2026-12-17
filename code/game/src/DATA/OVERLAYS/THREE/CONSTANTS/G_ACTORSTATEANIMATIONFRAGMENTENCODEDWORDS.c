#include "DATA/ACTION_CALLBACKS/BREAKABLE_PROXIMITY_AND_HEALTH_CALLBACK_ADDRESSES.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CD4C4_unclaimed_CE0F0_unclaimed_CE104_unclaimed_CE10C */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ActorStateAnimationFragmentEncodedWords, 4, 12)
".long addrLow_Action_UpdateBreakableProximity,0x801043D8,addrLow_Actionai_UpdateHealthFlag\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_ActorStateAnimationFragmentEncodedWords[3] = {
    (unsigned int)addrLow_Action_UpdateBreakableProximity, 0x801043D8, (unsigned int)addrLow_Actionai_UpdateHealthFlag,
};
#endif
#line 8

/* ROM-grounded data: src/rw_actor_state_animation_CE118_us_rev1.c */
unsigned int g_overlayThreeActorStateAnimationFragment10[3] = {
    0x3F800000, 0x00000000, 0x00000000,
};
#endif
