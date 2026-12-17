
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_46_us_rev1.c */
extern char g_PlayerStateNoOperationCallbackAddressDeVariant6[];
extern char g_PlayerSetSequenceFlag20CallbackAddressDe[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock12, 4, 8)
".long g_PlayerStateNoOperationCallbackAddressDeVariant6,g_PlayerSetSequenceFlag20CallbackAddressDe\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_overlayFiveLinkRecordLinkWordsBlock12[2] = {
    (unsigned int)g_PlayerStateNoOperationCallbackAddressDeVariant6, (unsigned int)g_PlayerSetSequenceFlag20CallbackAddressDe,
};
#endif
#line 9
#endif
