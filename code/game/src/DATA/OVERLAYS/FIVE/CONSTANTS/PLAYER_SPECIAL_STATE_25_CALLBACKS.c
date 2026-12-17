
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_25_us_rev1.c */
extern char g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant5[];
extern char g_PlayerSequence12StartCallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateSpecialCallbacks25UsRev1, 4, 8)
".long g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant5,g_PlayerSequence12StartCallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_PlayerStateSpecialCallbacks25UsRev1[2] = {
    (unsigned int)g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant5, (unsigned int)g_PlayerSequence12StartCallbackAddressUs,
};
#endif
#line 9
#endif
