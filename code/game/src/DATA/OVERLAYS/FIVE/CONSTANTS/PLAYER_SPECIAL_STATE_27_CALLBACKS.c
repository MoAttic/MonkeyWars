
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_27_us_rev1.c */
extern char g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant4[];
extern char g_PlayerSequence11StartCallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateSpecialCallbacks27UsRev1, 4, 8)
".long g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant4,g_PlayerSequence11StartCallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_PlayerStateSpecialCallbacks27UsRev1[2] = {
    (unsigned int)g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant4, (unsigned int)g_PlayerSequence11StartCallbackAddressUs,
};
#endif
#line 9
#endif
