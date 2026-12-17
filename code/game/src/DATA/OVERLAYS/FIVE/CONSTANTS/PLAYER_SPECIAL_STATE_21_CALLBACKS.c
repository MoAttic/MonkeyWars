
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_21_us_rev1.c */
extern char addrLow_Playerai_BeginRoundEndWait[];
extern char addrLow_Playerai_UpdateRoundEndWaitEntryVariant1[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateSpecialCallbacks21UsRev1, 4, 8)
".long addrLow_Playerai_BeginRoundEndWait,addrLow_Playerai_UpdateRoundEndWaitEntryVariant1\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_PlayerStateSpecialCallbacks21UsRev1[2] = {
    (unsigned int)addrLow_Playerai_BeginRoundEndWait, (unsigned int)addrLow_Playerai_UpdateRoundEndWaitEntryVariant1,
};
#endif
#line 9
#endif
