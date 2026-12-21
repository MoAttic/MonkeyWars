#include <stdint.h>

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_22_us_rev1.c */
extern char g_PlayerSequenceRunEndUpdateCallbackAddressUs[];
extern char g_PlayerSequence50StartCallbackAddressUs[];
#line 6
uintptr_t g_PlayerStateSpecialCallbacks22UsRev1[2] = {
    (uintptr_t)g_PlayerSequenceRunEndUpdateCallbackAddressUs, (uintptr_t)g_PlayerSequence50StartCallbackAddressUs,
};
#line 9
#endif
