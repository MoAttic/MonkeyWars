#include "DATA/ACTION_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CD4C4_unclaimed_CE0F0_unclaimed_CE104_unclaimed_CE10C_unclaimed_CE124_unclaimed_CE130_unclaimed_CE144_unclaimed_CE148_unclaimed_CE1F8_unclaimed_CE210_unclaimed_CE21C_unclaimed_CE230_unclaimed_CE234_unclaimed_CE29C_unclaimed_CE2B0_unclaimed_CE2B4_unclaimed_CE2D0_unclaimed_CE2D4_unclaimed_CE2F0_unclaimed_CE2F4_unclaimed_CE3C8_unclaimed_CE3DC_unclaimed_CE3E0 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ActorStateAnimationFragmentEncodedWordsBlock3, 4, 16)
".long addrLow_SpawnAI_DispatchSpawnChoice,addrLow_MovingAI_RequestInactiveOnEvent,0x00000000,0x000052DA\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_ActorStateAnimationFragmentEncodedWordsBlock3[4] = {
    (unsigned int)addrLow_SpawnAI_DispatchSpawnChoice, (unsigned int)addrLow_MovingAI_RequestInactiveOnEvent, 0x00000000, 0x000052DA,
};
#endif
#line 8

/* ROM-grounded data: src/rw_actor_state_animation_CE3F0_us_rev1.c */
unsigned int g_overlayThreeActorStateAnimationFragment7[3] = {
    0x3F800000, 0x00000000, 0x00000400,
};
#endif
