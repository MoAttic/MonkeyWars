#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#if defined(VERSION_EU_X)
#include "TYPES.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow2EnabledText;
#else
#line 5
extern char *g_menuToggleRow2EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow2DisabledText;
#else
#line 6
extern char *g_menuToggleRow2DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow3EnabledText;
#else
#line 7
extern char *g_menuToggleRow3EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow3DisabledText;
#else
#line 8
extern char *g_menuToggleRow3DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow4EnabledText;
#else
#line 9
extern char *g_menuToggleRow4EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow4DisabledText;
#else
#line 10
extern char *g_menuToggleRow4DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow5EnabledText;
#else
#line 11
extern char *g_menuToggleRow5EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow5DisabledText;
#else
#line 12
extern char *g_menuToggleRow5DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow6EnabledText;
#else
#line 13
extern char *g_menuToggleRow6EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow6DisabledText;
#else
#line 14
extern char *g_menuToggleRow6DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow7EnabledText;
#else
#line 15
extern char *g_menuToggleRow7EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow7DisabledText;
#else
#line 16
extern char *g_menuToggleRow7DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow8EnabledText;
#else
#line 17
extern char *g_menuToggleRow8EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow8DisabledText;
#else
#line 18
extern char *g_menuToggleRow8DisabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow9EnabledText;
#else
#line 19
extern char *g_menuToggleRow9EnabledText;
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_menuToggleRow9DisabledText;
#else
#line 20
extern char *g_menuToggleRow9DisabledText;
#endif
/* Picks the label of option row 2..9 from its on/off flag (the eu-x twin of Items_SelectOptionRowLabel, without the language table). */
#if __SIZEOF_POINTER__ > 4
typedef struct { s32 id; u8 pad4[0x10]; N64cGuestPtr text; } OptionRowEux;
#else
#line 22
typedef struct { s32 id; u8 pad4[0x10]; char **text; } OptionRowEux;
#endif
s32 Menu_UpdateOptionToggleLabel(OptionRowEux *row) {
    switch (row->id) {
    case 2:
    default:
        if (g_gameSettings.menuToggles[0] != 0) {
            row->text = &g_menuToggleRow2EnabledText;
        } else {
            row->text = &g_menuToggleRow2DisabledText;
        }
        break;
    case 3:
        if (g_gameSettings.menuToggles[1] != 0) {
            row->text = &g_menuToggleRow3EnabledText;
        } else {
            row->text = &g_menuToggleRow3DisabledText;
        }
        break;
    case 4:
        if (g_gameSettings.menuToggles[2] != 0) {
            row->text = &g_menuToggleRow4EnabledText;
        } else {
            row->text = &g_menuToggleRow4DisabledText;
        }
        break;
    case 5:
        if (g_gameSettings.menuToggles[3] != 0) {
            row->text = &g_menuToggleRow5EnabledText;
        } else {
            row->text = &g_menuToggleRow5DisabledText;
        }
        break;
    case 6:
        if (g_gameSettings.menuToggles[4] != 0) {
            row->text = &g_menuToggleRow6EnabledText;
        } else {
            row->text = &g_menuToggleRow6DisabledText;
        }
        break;
    case 7:
        if (g_gameSettings.menuToggles[5] != 0) {
            row->text = &g_menuToggleRow7EnabledText;
        } else {
            row->text = &g_menuToggleRow7DisabledText;
        }
        break;
    case 8:
        if (g_gameSettings.menuToggles[6] != 0) {
            row->text = &g_menuToggleRow8EnabledText;
        } else {
            row->text = &g_menuToggleRow8DisabledText;
        }
        break;
    case 9:
        if (g_gameSettings.menuToggles[8] != 0) {
            row->text = &g_menuToggleRow9EnabledText;
        } else {
            row->text = &g_menuToggleRow9DisabledText;
        }
        break;
    }
    return 0;
}
#endif
