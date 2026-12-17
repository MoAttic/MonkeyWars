
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_22_us_rev1.c */
extern char g_PlayerSequenceRunEndUpdateCallbackAddressUs[];
extern char g_PlayerSequence50StartCallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateSpecialCallbacks22UsRev1, 4, 8)
".long g_PlayerSequenceRunEndUpdateCallbackAddressUs,g_PlayerSequence50StartCallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_PlayerStateSpecialCallbacks22UsRev1[2] = {
    (unsigned int)g_PlayerSequenceRunEndUpdateCallbackAddressUs, (unsigned int)g_PlayerSequence50StartCallbackAddressUs,
};
#endif
#line 9
#endif
