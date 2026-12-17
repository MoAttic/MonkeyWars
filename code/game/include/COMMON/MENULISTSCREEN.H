#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MENULISTSCREEN_H
#define COMMON_MENULISTSCREEN_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct ChoiceMenuCellView;
struct MenuFrontendUpdatePlayModeMenu;
struct StateMenuUpdateScrollingChoiceScreen;
struct StateMenuUpdateScrollingChoiceScreen {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr menu;
#else
#line 9
    struct MenuFrontendUpdatePlayModeMenu *menu;
#endif
#line 10
    char pad4[0x8 - 0x4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr list;
#else
#line 11
    struct ChoiceMenuCellView *list;
#endif
#line 12
    s32 delay;
    s32 target;
    s32 seen;
};

struct MenuMenuCreateTitleButtonScreen;
struct ResourceSmpFlickerCreateFlickerWidget;
struct MenuMenuCreateTitleButtonScreen {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr title;
#else
#line 20
    void *title;
#endif
#line 21
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr button;
#else
#line 21
    void *button;
#endif
#line 22
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item;
#else
#line 22
    struct ResourceSmpFlickerCreateFlickerWidget *item;
#endif
#line 23
    s32 count;
    s32 selection;
};


struct MenuListScreen;
typedef struct MenuListScreen MenuListScreen;


struct Label;
struct MenuStepState;
struct MenuStepState {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr menu;
#else
#line 35
    void *menu;
#endif
#line 36
    char pad4[0x20 - 4];
    s32 value;
    char pad24[0x28 - 0x24];
    s32 item;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr label;
#else
#line 40
    struct Label *label;
#endif
#line 41
    char text[1];
};

struct MenuListScreen;
struct MenuListScreen {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr panels[2];
#else
#line 46
    void *panels[2];
#endif
#line 47
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr listB;
#else
#line 47
    void *listB;
#endif
#line 48
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr listA;
#else
#line 48
    void *listA;
#endif
#line 49
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr listC;
#else
#line 49
    void *listC;
#endif
#line 50
    s32 selection;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr window;
#else
#line 51
    void *window;
#endif
#line 52
};

struct StateMenuSelectAlternatePlayerSettingsEntry;
struct StateMenuSelectAlternatePlayerSettingsEntry {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr c;
#else
#line 56
    void *c;
#endif
#line 57
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr d;
#else
#line 57
    void *d;
#endif
#line 58
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr b;
#else
#line 58
    void *b;
#endif
#line 59
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr a;
#else
#line 59
    void *a;
#endif
#line 60
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr e;
#else
#line 60
    void *e;
#endif
#line 61
};

struct StateMenuSelectPlayerSettingsEntry;
struct StateMenuSelectPlayerSettingsEntry {
    char pad0[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr c;
#else
#line 66
    void *c;
#endif
#line 67
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr d;
#else
#line 67
    void *d;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr b;
#else
#line 68
    void *b;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr a;
#else
#line 69
    void *a;
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr e;
#else
#line 70
    void *e;
#endif
#line 71
};




extern s32 g_playerSettingsSlotNumberFormat;


extern void Random_SetMenuChoiceResult(s32);

extern FieldRow g_scrollingChoiceEventIds[];
extern FieldRow g_scrollingChoiceEventKinds[];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENULISTSCREEN_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENULISTSCREEN_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
