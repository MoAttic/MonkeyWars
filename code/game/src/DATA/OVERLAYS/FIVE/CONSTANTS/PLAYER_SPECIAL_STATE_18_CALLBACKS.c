
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_18_us_rev1.c */
extern char g_Playerai_ResetPlayerAfterDeathAddress[];
extern char g_PlayerState18EmptyHookAddress[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_PlayerStateSpecialCallbacks18UsRev1, 4, 8)
".long g_Playerai_ResetPlayerAfterDeathAddress,g_PlayerState18EmptyHookAddress\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_PlayerStateSpecialCallbacks18UsRev1[2] = {
    (unsigned int)g_Playerai_ResetPlayerAfterDeathAddress, (unsigned int)g_PlayerState18EmptyHookAddress,
};
#endif
#line 9
#endif
