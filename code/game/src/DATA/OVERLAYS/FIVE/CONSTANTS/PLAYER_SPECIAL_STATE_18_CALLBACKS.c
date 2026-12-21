#include <stdint.h>

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_18_us_rev1.c */
extern char g_Playerai_ResetPlayerAfterDeathAddress[];
extern char g_PlayerState18EmptyHookAddress[];
#line 6
uintptr_t g_PlayerStateSpecialCallbacks18UsRev1[2] = {
    (uintptr_t)g_Playerai_ResetPlayerAfterDeathAddress, (uintptr_t)g_PlayerState18EmptyHookAddress,
};
#line 9
#endif
