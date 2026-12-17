
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_28_us_rev1.c */
extern char g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant6[];
extern char g_PlayerSequence13StartCallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateSpecialCallbacks28UsRev1, 4, 8)
".long g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant6,g_PlayerSequence13StartCallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_PlayerStateSpecialCallbacks28UsRev1[2] = {
    (unsigned int)g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant6, (unsigned int)g_PlayerSequence13StartCallbackAddressUs,
};
#endif
#line 9
#endif
