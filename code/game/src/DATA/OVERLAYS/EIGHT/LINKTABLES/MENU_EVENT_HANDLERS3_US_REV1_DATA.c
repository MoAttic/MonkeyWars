#include <stdint.h>
#include "DATA/OVLTBL/MENU_EVENT_HANDLERS3_US_REV1_DATA.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800E451C_unclaimed_E5128_unclaimed_E5130 */
#line 5
uintptr_t g_MenuEventHandlers3UsRev1EncodedWords[1] = {
    (uintptr_t)g_options_CreateOptionsPageEntry,
};
#line 8

#line 9
uintptr_t g_menuEventHandlers3_us_rev1[12] = {
    0x00000E03, 0x00000004, (uintptr_t)g_menu_DestroyOptionsPageEntry, 0x00000002, 0x00000004, (uintptr_t)g_frontend_CloseOptionsPageEntry, 0x00000001, 0x00000004,
    (uintptr_t)g_frontend_HandleOptionsPageShortcutEntry, 0x00000000, 0x00000000, 0x00000000,
};
#line 13
#endif
