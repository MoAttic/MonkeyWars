
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_44_us_rev1.c */
extern char g_Playerai_UpdateSequence74RunEndPoseCallbackAddressUs[];
extern char g_Playerai_InitializeActorModelEffectCallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock10, 4, 8)
".long g_Playerai_UpdateSequence74RunEndPoseCallbackAddressUs,g_Playerai_InitializeActorModelEffectCallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_overlayFiveLinkRecordLinkWordsBlock10[2] = {
    (unsigned int)g_Playerai_UpdateSequence74RunEndPoseCallbackAddressUs, (unsigned int)g_Playerai_InitializeActorModelEffectCallbackAddressUs,
};
#endif
#line 9
#endif
