#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_OPTIONS_TYPES_H
#define MENU_OPTIONS_TYPES_H
#include "TYPES.H"
struct MenuWidget;
struct MenuListWidget;
typedef struct Shared_OptionsScreen Shared_OptionsScreen;
struct Shared_OptionsScreen {
    u32 unknown00[7];
    s32 cursor;
    void *leftTab;
#line 11
    s32 leftStep;
    void *rightTab;
#line 13
    s32 rightStep;
    s32 page;
    s32 pages;
    void *title;
#line 17
    void *marker;
#line 18
    void *header;
#line 19
    void *footer;
#line 20
    void *pakIcon;
#line 21
    void *rumbleIcon;
#line 22
    void *slider;
#line 23
    void *firstList;
#line 24
    void *secondList;
#line 25
    s32 state;
    s32 selection;
    s32 sound;
    void *prompt;
#line 29
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
