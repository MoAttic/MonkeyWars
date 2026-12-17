
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_39_us_rev1.c */
extern char g_PlayerTrackNearbyAimTargetCallbackAddressUs[];
extern char g_PlayerState39EmptyHookAddress[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock5, 4, 8)
".long g_PlayerState39EmptyHookAddress,g_PlayerTrackNearbyAimTargetCallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_overlayFiveLinkRecordLinkWordsBlock5[2] = {
    (unsigned int)g_PlayerState39EmptyHookAddress, (unsigned int)g_PlayerTrackNearbyAimTargetCallbackAddressUs,
};
#endif
#line 9
#endif
