#include <stdint.h>
#include "DATA/PLAYER_STUN/PLAYER_RESETSTUNFLAGS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_20_us_rev1.c */
#line 5
uintptr_t g_PlayerStateSpecialCallbacks20UsRev1[2] = {
    (uintptr_t)Player_ResetStunFlags, (uintptr_t)g_playerStateCallbacks20SecondTargetUsRev1,
};
#line 8
#endif
