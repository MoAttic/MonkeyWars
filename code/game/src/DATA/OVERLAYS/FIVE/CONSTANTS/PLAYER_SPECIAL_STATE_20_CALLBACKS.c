#include "DATA/PLAYER_STUN/PLAYER_RESETSTUNFLAGS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_20_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateSpecialCallbacks20UsRev1, 4, 8)
".long addrLow_Player_ResetStunFlags,g_playerStateCallbacks20SecondTargetUsRev1\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_PlayerStateSpecialCallbacks20UsRev1[2] = {
    (unsigned int)addrLow_Player_ResetStunFlags, (unsigned int)g_playerStateCallbacks20SecondTargetUsRev1,
};
#endif
#line 8
#endif
