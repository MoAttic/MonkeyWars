#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr leftTab;
#else
#line 10
    struct MenuWidget *leftTab;
#endif
#line 11
    s32 leftStep;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr rightTab;
#else
#line 12
    struct MenuWidget *rightTab;
#endif
#line 13
    s32 rightStep;
    s32 page;
    s32 pages;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr title;
#else
#line 16
    void *title;
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr marker;
#else
#line 17
    struct MenuWidget *marker;
#endif
#line 18
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr header;
#else
#line 18
    struct MenuWidget *header;
#endif
#line 19
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr footer;
#else
#line 19
    struct MenuWidget *footer;
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pakIcon;
#else
#line 20
    struct MenuWidget *pakIcon;
#endif
#line 21
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr rumbleIcon;
#else
#line 21
    struct MenuWidget *rumbleIcon;
#endif
#line 22
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr slider;
#else
#line 22
    void *slider;
#endif
#line 23
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr firstList;
#else
#line 23
    struct MenuListWidget *firstList;
#endif
#line 24
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr secondList;
#else
#line 24
    struct MenuListWidget *secondList;
#endif
#line 25
    s32 state;
    s32 selection;
    s32 sound;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prompt;
#else
#line 28
    struct MenuWidget *prompt;
#endif
#line 29
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_OPTIONS_TYPES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_OPTIONS_TYPES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
