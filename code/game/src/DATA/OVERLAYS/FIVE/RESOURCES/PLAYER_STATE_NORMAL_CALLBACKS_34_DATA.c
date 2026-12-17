#include "DATA/PLAYER_CALLBACKS/OVERLAY_FIVE_CALLBACK_ROM_ENTRY.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_34_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateNormalCallbacks34Words, 4, 8)
".long g_playerStateCallbacks34FirstTargetUsRev1,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_PlayerStateNormalCallbacks34Words[2] = {
    (unsigned int)g_playerStateCallbacks34FirstTargetUsRev1, 0x00000000,
};
#endif
#line 8
#endif
