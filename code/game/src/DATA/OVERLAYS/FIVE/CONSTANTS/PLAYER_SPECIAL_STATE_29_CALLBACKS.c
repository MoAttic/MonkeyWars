
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_29_us_rev1.c */
extern char g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant7[];
extern char g_PlayerSequence14StartCallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateSpecialCallbacks29UsRev1, 4, 8)
".long g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant7,g_PlayerSequence14StartCallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_PlayerStateSpecialCallbacks29UsRev1[2] = {
    (unsigned int)g_PlayerSequenceRunEndUpdateCallbackAddressUsVariant7, (unsigned int)g_PlayerSequence14StartCallbackAddressUs,
};
#endif
#line 9
#endif
