
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_40_us_rev1.c */
extern char g_playerStateCallbacks40FirstTargetUsRev1[];
extern char g_PlayerStateNoOperationCallbackAddressDeVariant4[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock6, 4, 8)
".long g_playerStateCallbacks40FirstTargetUsRev1,g_PlayerStateNoOperationCallbackAddressDeVariant4\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_overlayFiveLinkRecordLinkWordsBlock6[2] = {
    (unsigned int)g_playerStateCallbacks40FirstTargetUsRev1, (unsigned int)g_PlayerStateNoOperationCallbackAddressDeVariant4,
};
#endif
#line 9
#endif
