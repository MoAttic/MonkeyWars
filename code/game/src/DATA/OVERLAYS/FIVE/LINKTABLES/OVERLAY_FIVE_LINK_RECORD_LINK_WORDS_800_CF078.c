
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_35_us_rev1.c */
extern char g_PlayerInterpolateTravelTargetCallbackAddressUs[];
extern char addrLow_Playerai_InitializeActorModelEffect[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock1, 4, 8)
".long addrLow_Playerai_InitializeActorModelEffect,g_PlayerInterpolateTravelTargetCallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_overlayFiveLinkRecordLinkWordsBlock1[2] = {
    (unsigned int)addrLow_Playerai_InitializeActorModelEffect, (unsigned int)g_PlayerInterpolateTravelTargetCallbackAddressUs,
};
#endif
#line 9
#endif
