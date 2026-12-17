
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_38_us_rev1.c */
extern char g_PlayerUpdateHeldActorReleaseCallbackAddressUs[];
extern char addrLow_Playerai_OffsetActorForState15[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_overlayFiveLinkRecordLinkWordsBlock4, 4, 8)
".long addrLow_Playerai_OffsetActorForState15,g_PlayerUpdateHeldActorReleaseCallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_overlayFiveLinkRecordLinkWordsBlock4[2] = {
    (unsigned int)addrLow_Playerai_OffsetActorForState15, (unsigned int)g_PlayerUpdateHeldActorReleaseCallbackAddressUs,
};
#endif
#line 9
#endif
