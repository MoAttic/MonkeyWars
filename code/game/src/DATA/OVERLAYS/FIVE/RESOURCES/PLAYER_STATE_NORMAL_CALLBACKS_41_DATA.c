
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_normal_callbacks_41_us_rev1.c */
extern char g_Playerai_UpdateSequence71RunEndPoseCallbackAddressUs[];
extern char g_Playerai_StartPlayerSequence72CallbackAddressUs[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateNormalCallbacks41Words, 4, 8)
".long g_Playerai_UpdateSequence71RunEndPoseCallbackAddressUs,g_Playerai_StartPlayerSequence72CallbackAddressUs\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_playerStateNormalCallbacks41Words[2] = {
    (unsigned int)g_Playerai_UpdateSequence71RunEndPoseCallbackAddressUs, (unsigned int)g_Playerai_StartPlayerSequence72CallbackAddressUs,
};
#endif
#line 9
#endif
