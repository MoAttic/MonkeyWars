#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "stddef.h"
#include "TYPES.H"

/* Acts on the mode of the menu held first in the block g_optionsPage points to: in mode 4 it calls
   MarkMenuEventHandled and then either SmXlate_SwitchScreen with the block's word at 0x20, when that is not -1,
   or Menu_ReturnToPreviousScreen. Returns zero. */




#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsPage;
#else
#line 13
extern GUEST_PTR_FIELD(void *) g_optionsPage;
#define g_optionsPage STORAGE_VIEW(g_optionsPage, struct StateFrontendUpdateOptionsPageExit *)
#endif

extern s32 SmpSlider_GetTransitionMode(void *);

extern void MarkMenuEventHandled(void);

extern void SmXlate_SwitchScreen(s32);

extern void Menu_ReturnToPreviousScreen(void);

#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
enum { SHORTCUT_RESET = 80, SHORTCUT_SIX = 87, SHORTCUT_FIVE = 88 };
#elif defined(VERSION_EU_X)
enum { SHORTCUT_RESET = 92, SHORTCUT_SIX = 82, SHORTCUT_FIVE = 85 };
#endif

/* Handles the menu shortcut codes by selecting an entry and refreshing the screen. */


extern void MarkMenuEventHandled(void),Menu_CommitOptionsPage(void),SmpSlider_SetTransitionMode(void *,s32);

extern short Menu_GetFocusedElementId(void);

s32 Frontend_UpdateOptionsPageExit(void) {
#if __SIZEOF_POINTER__ > 4
    switch (SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_optionsPage, struct StateFrontendUpdateOptionsPageExit *)->menu, void *))) {
#else
#line 37
    switch (SmpSlider_GetTransitionMode(g_optionsPage->menu)) {
#endif
#line 38
    case 3:
        break;
    case 4:
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_optionsPage, struct StateFrontendUpdateOptionsPageExit *)->value != -1) {
#else
#line 42
        if (g_optionsPage->value != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
            SmXlate_SwitchScreen(GUEST_GET(g_optionsPage, struct StateFrontendUpdateOptionsPageExit *)->value);
#else
#line 43
            SmXlate_SwitchScreen(g_optionsPage->value);
#endif
        } else {
            Menu_ReturnToPreviousScreen();
        }
        break;
    }
    return 0;
}

s32 Frontend_HandleOptionsPageShortcut(void) {
    s32 focusedElementIdResult;
    s32 shortcutHandled;
    MarkMenuEventHandled();
    shortcutHandled = 1;
    focusedElementIdResult = Menu_GetFocusedElementId();
    switch(focusedElementIdResult) {
#if __SIZEOF_POINTER__ > 4
    case SHORTCUT_RESET:GUEST_GET(g_optionsPage, struct StateFrontendUpdateOptionsPageExit *)->value=-1;break;
#else
#line 59
    case SHORTCUT_RESET:g_optionsPage->value=-1;break;
#endif
#if __SIZEOF_POINTER__ > 4
    case SHORTCUT_SIX:GUEST_GET(g_optionsPage, struct StateFrontendUpdateOptionsPageExit *)->value=6;break;
#else
#line 60
    case SHORTCUT_SIX:g_optionsPage->value=6;break;
#endif
#if __SIZEOF_POINTER__ > 4
    case SHORTCUT_FIVE:GUEST_GET(g_optionsPage, struct StateFrontendUpdateOptionsPageExit *)->value=5;break;
#else
#line 61
    case SHORTCUT_FIVE:g_optionsPage->value=5;break;
#endif
    default:shortcutHandled=0;break;
    }
    if (shortcutHandled == 1) {
        Menu_CommitOptionsPage();
#if __SIZEOF_POINTER__ > 4
        SmpSlider_SetTransitionMode(GUEST_GET(GUEST_GET(g_optionsPage, struct StateFrontendUpdateOptionsPageExit *)->menu, void *), 2);
#else
#line 66
        SmpSlider_SetTransitionMode(g_optionsPage->menu, 2);
#endif
#line 67
    }
    return 0;
}
