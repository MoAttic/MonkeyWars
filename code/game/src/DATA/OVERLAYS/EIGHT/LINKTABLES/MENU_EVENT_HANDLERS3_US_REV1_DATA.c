#include "DATA/OVLTBL/MENU_EVENT_HANDLERS3_US_REV1_DATA.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E451C_unclaimed_E5128_unclaimed_E5130 */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_MenuEventHandlers3UsRev1EncodedWords, 4, 4)
".long g_options_CreateOptionsPageEntry\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_MenuEventHandlers3UsRev1EncodedWords[1] = {
    (unsigned int)g_options_CreateOptionsPageEntry,
};
#endif
#line 8

#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_menuEventHandlers3_us_rev1, 4, 48)
".long 0x00000E03,0x00000004,g_menu_DestroyOptionsPageEntry,0x00000002,0x00000004,g_frontend_CloseOptionsPageEntry,0x00000001,0x00000004\n"
".long g_frontend_HandleOptionsPageShortcutEntry,0x00000000,0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 9
unsigned int g_menuEventHandlers3_us_rev1[12] = {
    0x00000E03, 0x00000004, (unsigned int)g_menu_DestroyOptionsPageEntry, 0x00000002, 0x00000004, (unsigned int)g_frontend_CloseOptionsPageEntry, 0x00000001, 0x00000004,
    (unsigned int)g_frontend_HandleOptionsPageShortcutEntry, 0x00000000, 0x00000000, 0x00000000,
};
#endif
#line 13
#endif
