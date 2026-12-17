#include "DATA/ACTION_CALLBACKS/DAMAGEAI_GETDEFINITIONVALUE.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CD4C4_unclaimed_CE0F0_unclaimed_CE104_unclaimed_CE10C_unclaimed_CE124_unclaimed_CE130_unclaimed_CE144_unclaimed_CE148_unclaimed_CE1F8_unclaimed_CE210_unclaimed_CE21C_unclaimed_CE230_unclaimed_CE234_unclaimed_CE29C_unclaimed_CE2B0_unclaimed_CE2B4_unclaimed_CE2D0_unclaimed_CE2D4 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ActorStateAnimationFragmentEncodedWordsBlock2, 4, 16)
".long addrLow_Device_RespondToActivation,addrLow_Device_ClearCollisionFlagsOnHit,0x801043D8,addrLow_DamageAI_GetDefinitionValue\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_ActorStateAnimationFragmentEncodedWordsBlock2[4] = {
    (unsigned int)addrLow_Device_RespondToActivation, (unsigned int)addrLow_Device_ClearCollisionFlagsOnHit, 0x801043D8, (unsigned int)addrLow_DamageAI_GetDefinitionValue,
};
#endif
#line 8

/* ROM-grounded data: src/rw_actor_state_animation_CE2E4_us_rev1.c */
unsigned int g_overlayThreeActorStateAnimationFragment4[3] = {
    0x3F800000, 0x00000000, 0x00000000,
};
#endif
