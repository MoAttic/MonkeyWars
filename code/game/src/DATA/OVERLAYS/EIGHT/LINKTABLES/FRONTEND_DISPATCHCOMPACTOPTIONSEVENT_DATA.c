#include "DATA/OVLTBL/FRONTEND_DISPATCHCOMPACTOPTIONSEVENT_DATA.H"

#if defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_menuEventHandlers1_us_rev1, 4, 72)
".long 0x00000E08,0x0000000B,g_frontend_ActivateCompactOptionsPageEntry,0x00000E06,0x0000000B,g_frontend_CreateGameOptionsScreenEntry,0x00000E03,0x0000000B\n"
".long g_frontend_DestroyCompactOptionsPageEntry,0x00000002,0x0000000B,g_frontend_CloseCompactOptionsPageEntry,0x00000001,0x0000000B,g_frontend_HandleCompactOptionsShortcutEntry,0x00000000\n"
".long 0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 4
unsigned int g_menuEventHandlers1_us_rev1[18] = {
    0x00000E08, 0x0000000B, (unsigned int)g_frontend_ActivateCompactOptionsPageEntry, 0x00000E06, 0x0000000B, (unsigned int)g_frontend_CreateGameOptionsScreenEntry, 0x00000E03, 0x0000000B,
    (unsigned int)g_frontend_DestroyCompactOptionsPageEntry, 0x00000002, 0x0000000B, (unsigned int)g_frontend_CloseCompactOptionsPageEntry, 0x00000001, 0x0000000B, (unsigned int)g_frontend_HandleCompactOptionsShortcutEntry, 0x00000000,
    0x00000000, 0x00000000,
};
#endif
#line 9
#endif
