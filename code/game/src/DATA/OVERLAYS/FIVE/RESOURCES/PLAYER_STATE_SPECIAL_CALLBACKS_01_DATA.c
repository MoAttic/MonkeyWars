
#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_player_state_special_callbacks_01_us_rev1.c */
extern char g_Player_UpdateFlyModeAddress[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_playerStateSpecialCallbacks01Words, 4, 8)
".long 0x00000000,g_Player_UpdateFlyModeAddress\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_playerStateSpecialCallbacks01Words[2] = {
    0x00000000, (unsigned int)g_Player_UpdateFlyModeAddress,
};
#endif
#line 8
#endif
