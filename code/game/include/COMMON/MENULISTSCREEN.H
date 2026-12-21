#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_MENULISTSCREEN_H
#define COMMON_MENULISTSCREEN_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct ChoiceMenuCellView;
struct MenuFrontendUpdatePlayModeMenu;
struct StateMenuUpdateScrollingChoiceScreen;
struct StateMenuUpdateScrollingChoiceScreen {
    void *menu;
#line 10
    char pad4[0x8 - 0x4];
    void *list;
#line 12
    s32 delay;
    s32 target;
    s32 seen;
};

struct MenuMenuCreateTitleButtonScreen;
struct ResourceSmpFlickerCreateFlickerWidget;
struct MenuMenuCreateTitleButtonScreen {
    void *title;
#line 21
    void *button;
#line 22
    void *item;
#line 23
    s32 count;
    s32 selection;
};


struct MenuListScreen;
typedef struct MenuListScreen MenuListScreen;


struct Label;
struct MenuStepState;
struct MenuStepState {
    void *menu;
#line 36
    char pad4[0x20 - 4];
    s32 value;
    char pad24[0x28 - 0x24];
    s32 item;
    void *label;
#line 41
    char text[1];
};

struct MenuListScreen;
struct MenuListScreen {
    void *panels[2];
#line 47
    void *listB;
#line 48
    void *listA;
#line 49
    void *listC;
#line 50
    s32 selection;
    void *window;
#line 52
};

struct StateMenuSelectAlternatePlayerSettingsEntry;
struct StateMenuSelectAlternatePlayerSettingsEntry {
    void *c;
#line 57
    void *d;
#line 58
    void *b;
#line 59
    void *a;
#line 60
    void *e;
#line 61
};

struct StateMenuSelectPlayerSettingsEntry;
struct StateMenuSelectPlayerSettingsEntry {
    char pad0[8];
    void *c;
#line 67
    void *d;
#line 68
    void *b;
#line 69
    void *a;
#line 70
    void *e;
#line 71
};




extern s32 g_playerSettingsSlotNumberFormat;


extern void Random_SetMenuChoiceResult(s32);

extern FieldRow g_scrollingChoiceEventIds[];
extern FieldRow g_scrollingChoiceEventKinds[];
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
