#include "DATA/OVLTBL/FRONTEND_DISPATCHTABOPTIONSEVENT_DATA.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_menuEventHandlers2_us_rev1, 4, 84)
".long 0x00000E08,0x00000016,g_menu_AnimateTabOptionsMenuEntry,0x00000E0A,0x00000016,g_menu_FinishTabOptionsTransitionEntry,0x00000E06,0x00000016\n"
".long g_options_OpenOptionsScreenEntry,0x00000E03,0x00000016,g_frontend_DestroyTabOptionsPageEntry,0x00000002,0x00000016,g_frontend_ConsumeTabOptionsEventEntry,0x00000001\n"
".long 0x00000016,g_frontend_HandleTabOptionsShortcutEntry,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int g_menuEventHandlers2_us_rev1[21] = {
    0x00000E08, 0x00000016, (unsigned int)g_menu_AnimateTabOptionsMenuEntry, 0x00000E0A, 0x00000016, (unsigned int)g_menu_FinishTabOptionsTransitionEntry, 0x00000E06, 0x00000016,
    (unsigned int)g_options_OpenOptionsScreenEntry, 0x00000E03, 0x00000016, (unsigned int)g_frontend_DestroyTabOptionsPageEntry, 0x00000002, 0x00000016, (unsigned int)g_frontend_ConsumeTabOptionsEventEntry, 0x00000001,
    0x00000016, (unsigned int)g_frontend_HandleTabOptionsShortcutEntry, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 9
#endif
