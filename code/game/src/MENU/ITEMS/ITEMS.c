#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"

/* 800DE794.CPP */
#if defined(VERSION_DE)
char g_itemsConstantWords[12] =
    "d\000\000\000 %3d\000\000\000";
#endif

/* 8043EA40.CPP */
#if defined(VERSION_EU)
extern u8 g_europeanMenuToggleRow2;
extern u8 g_europeanMenuToggleRow3;
extern u8 g_europeanMenuToggleRow4;
extern u8 g_europeanMenuToggleRow5;
extern u8 g_europeanMenuToggleRow6;
extern u8 g_europeanMenuToggleRow7;
extern u8 g_europeanMenuToggleRow8;
extern u8 g_europeanMenuToggleRow9;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow2EnabledText[];
#else
#line 21
extern char *g_europeanMenuToggleRow2EnabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow2DisabledText[];
#else
#line 22
extern char *g_europeanMenuToggleRow2DisabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow3EnabledText[];
#else
#line 23
extern char *g_europeanMenuToggleRow3EnabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow3DisabledText[];
#else
#line 24
extern char *g_europeanMenuToggleRow3DisabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow4EnabledText[];
#else
#line 25
extern char *g_europeanMenuToggleRow4EnabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow4DisabledText[];
#else
#line 26
extern char *g_europeanMenuToggleRow4DisabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow5EnabledText[];
#else
#line 27
extern char *g_europeanMenuToggleRow5EnabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow5DisabledText[];
#else
#line 28
extern char *g_europeanMenuToggleRow5DisabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow6EnabledText[];
#else
#line 29
extern char *g_europeanMenuToggleRow6EnabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow6DisabledText[];
#else
#line 30
extern char *g_europeanMenuToggleRow6DisabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow7EnabledText[];
#else
#line 31
extern char *g_europeanMenuToggleRow7EnabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow7DisabledText[];
#else
#line 32
extern char *g_europeanMenuToggleRow7DisabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow8EnabledText[];
#else
#line 33
extern char *g_europeanMenuToggleRow8EnabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow8DisabledText[];
#else
#line 34
extern char *g_europeanMenuToggleRow8DisabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow9EnabledText[];
#else
#line 35
extern char *g_europeanMenuToggleRow9EnabledText[];
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_europeanMenuToggleRow9DisabledText[];
#else
#line 36
extern char *g_europeanMenuToggleRow9DisabledText[];
#endif
/* Picks the label for each of the eight option rows (ids 2..9): the first text when the row's flag is set, else the second. */
#if __SIZEOF_POINTER__ > 4
typedef struct { s32 id; u8 pad4[0x10]; N64cGuestPtr text; } OptionRowEu;
#else
#line 38
typedef struct { s32 id; u8 pad4[0x10]; char ***text; } OptionRowEu;
#endif
s32 Items_SelectOptionRowLabel(OptionRowEu *row) {
    switch (row->id) {
    default:
    case 2:
        if (g_europeanMenuToggleRow2) {
            row->text = g_europeanMenuToggleRow2EnabledText;
        } else {
            row->text = g_europeanMenuToggleRow2DisabledText;
        }
        break;
    case 3:
        if (g_europeanMenuToggleRow3) {
            row->text = g_europeanMenuToggleRow3EnabledText;
        } else {
            row->text = g_europeanMenuToggleRow3DisabledText;
        }
        break;
    case 4:
        if (g_europeanMenuToggleRow4) {
            row->text = g_europeanMenuToggleRow4EnabledText;
        } else {
            row->text = g_europeanMenuToggleRow4DisabledText;
        }
        break;
    case 5:
        if (g_europeanMenuToggleRow5) {
            row->text = g_europeanMenuToggleRow5EnabledText;
        } else {
            row->text = g_europeanMenuToggleRow5DisabledText;
        }
        break;
    case 6:
        if (g_europeanMenuToggleRow6) {
            row->text = g_europeanMenuToggleRow6EnabledText;
        } else {
            row->text = g_europeanMenuToggleRow6DisabledText;
        }
        break;
    case 7:
        if (g_europeanMenuToggleRow7) {
            row->text = g_europeanMenuToggleRow7EnabledText;
        } else {
            row->text = g_europeanMenuToggleRow7DisabledText;
        }
        break;
    case 8:
        if (g_europeanMenuToggleRow8) {
            row->text = g_europeanMenuToggleRow8EnabledText;
        } else {
            row->text = g_europeanMenuToggleRow8DisabledText;
        }
        break;
    case 9:
        if (g_europeanMenuToggleRow9) {
            row->text = g_europeanMenuToggleRow9EnabledText;
        } else {
            row->text = g_europeanMenuToggleRow9DisabledText;
        }
        break;
    }
    return 0;
}
#endif

/* 80443530.CPP */
#if defined(VERSION_EU_X)
#include "TYPES.H"
extern s32 g_activeActorKind;
extern s32 Menu_ClassifyResourceRange(s32);

void Items_PrepareMenuReturnEuX(void) {
    g_controllerReturnResourceRange = Menu_ClassifyResourceRange(g_activeActorKind);
    g_controllerReturnPending = 1;
}
#endif
