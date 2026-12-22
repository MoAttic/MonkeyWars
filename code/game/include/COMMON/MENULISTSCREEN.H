#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_MENULISTSCREEN_H
#define COMMON_MENULISTSCREEN_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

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





extern s32 g_playerSettingsSlotNumberFormat;


extern void Random_SetMenuChoiceResult(s32);

extern FieldRow g_scrollingChoiceEventIds[];
extern FieldRow g_scrollingChoiceEventKinds[];
#if defined(__has_include)
#endif
#endif
