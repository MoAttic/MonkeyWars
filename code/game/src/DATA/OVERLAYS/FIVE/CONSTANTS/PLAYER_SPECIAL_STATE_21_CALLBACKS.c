#include <stdint.h>

/* ROM-grounded data: src/rw_player_state_special_callbacks_21_us_rev1.c */
extern char Playerai_BeginRoundEndWait[];
extern char Playerai_UpdateRoundEndWait[];
#line 6
uintptr_t g_PlayerStateSpecialCallbacks21UsRev1[2] = {
    (uintptr_t)Playerai_BeginRoundEndWait, (uintptr_t)Playerai_UpdateRoundEndWait,
};
#line 9
