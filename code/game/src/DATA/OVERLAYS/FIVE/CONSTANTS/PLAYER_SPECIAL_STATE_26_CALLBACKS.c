
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_26_us_rev1.c */
extern char g_Playerai_UpdateSequence60RunEndPoseCallbackAddressUs[];
extern char g_Playerai_StartPlayerSequence71CallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateSpecialCallbacks26UsRev1, 4, 8)
".long g_Playerai_UpdateSequence60RunEndPoseCallbackAddressUs,g_Playerai_StartPlayerSequence71CallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_PlayerStateSpecialCallbacks26UsRev1[2] = {
    (unsigned int)g_Playerai_UpdateSequence60RunEndPoseCallbackAddressUs, (unsigned int)g_Playerai_StartPlayerSequence71CallbackAddressUs,
};
#endif
#line 9
#endif
