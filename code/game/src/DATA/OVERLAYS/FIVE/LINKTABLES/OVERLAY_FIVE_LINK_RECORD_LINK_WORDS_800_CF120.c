
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_42_us_rev1.c */
extern char g_Playerai_UpdateSequence72RunEndPoseCallbackAddressUs[];
extern char g_Playerai_StartPlayerSequence73CallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock8, 4, 8)
".long g_Playerai_UpdateSequence72RunEndPoseCallbackAddressUs,g_Playerai_StartPlayerSequence73CallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_overlayFiveLinkRecordLinkWordsBlock8[2] = {
    (unsigned int)g_Playerai_UpdateSequence72RunEndPoseCallbackAddressUs, (unsigned int)g_Playerai_StartPlayerSequence73CallbackAddressUs,
};
#endif
#line 9
#endif
