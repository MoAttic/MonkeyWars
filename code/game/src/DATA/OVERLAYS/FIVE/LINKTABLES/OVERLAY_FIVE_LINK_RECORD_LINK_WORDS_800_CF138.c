
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_43_us_rev1.c */
extern char g_Playerai_UpdateSequence73RunEndPoseCallbackAddressUs[];
extern char g_Playerai_StartPlayerSequence74CallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock9, 4, 8)
".long g_Playerai_UpdateSequence73RunEndPoseCallbackAddressUs,g_Playerai_StartPlayerSequence74CallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_overlayFiveLinkRecordLinkWordsBlock9[2] = {
    (unsigned int)g_Playerai_UpdateSequence73RunEndPoseCallbackAddressUs, (unsigned int)g_Playerai_StartPlayerSequence74CallbackAddressUs,
};
#endif
#line 9
#endif
