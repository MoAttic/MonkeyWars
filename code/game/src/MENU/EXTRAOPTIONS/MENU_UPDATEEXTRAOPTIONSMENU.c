#include "COMMON/SCREEN.H"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "stddef.h"
#include "TYPES.H"
#include "MENU/MENU_REFRESHEXTRAOPTIONLOCKS.H"
#include "MENU/MENU_SCROLLOPTIONSKEYPAD.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif
extern MenuWidget *Node_FindWidgetByResourceId(void *, s32);

/* Calls Widget_SetWidgetFlag08_EquipActivateequipmentpanel with zero on the object at offset 0x20 of the structure g_extraOptionsScreen points
   to, and with one on the entry 0x3AB that Node_FindWidgetByResourceId finds in the list at offset 8, then sets
   the word at offset 0x34. */


extern void Widget_SetWidgetFlag08(void *, s32);

/* Advances the animation frame countdown and wraps exhausted frames. */


 /* extern */
void Menu_AdvanceTextRows(void);

 /* extern */


/* Releases the object g_extraOptionsScreen holds through Cache_FreeMemory, clears g_extraOptionsScreen and returns zero. */



/* Polls the dialog of screen g_extraOptionsScreen through SmpSlider_GetTransitionMode: state 3 opens the screen through
   Menu_ScrollOptionsKeypad while its word at 0x34 is zero, and otherwise, when g_combinedControllerProfile.buttons is 0x433, marks the
   screen confirmed at 0x38 and calls Menu_RefreshExtraOptionLocks; state 4 calls MarkMenuEventHandled and waits 3
   through SmXlate_SwitchScreen. Returns zero. */





extern s32 SmpSlider_GetTransitionMode(void *);


extern void SmXlate_SwitchScreen(s32);
#if RAGE_NATIVE_SETTINGS
extern s32 Menu_GetPreviousScreenOwner(s32);
extern void Menu_ReturnToPreviousScreen(void);
#endif

void Menu_ShowExtraOptionsPanel(void) {
#if __SIZEOF_POINTER__ > 4
    Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->pad, void *), 0);
#else
#line 47
    Widget_SetWidgetFlag08(g_extraOptionsScreen->pad, 0);
#endif
#line 48
#if __SIZEOF_POINTER__ > 4
#if defined(VERSION_DE)
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), 933), 1);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), 939), 1);
#elif defined(VERSION_EU_X)
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), 943), 1);
#endif
#else
#line 48
#if defined(VERSION_DE)
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, 933), 1);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, 939), 1);
#elif defined(VERSION_EU_X)
    Widget_SetWidgetFlag08(Node_FindWidgetByResourceId(g_extraOptionsScreen->window, 943), 1);
#endif
#endif
#line 55
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->open = 1;
#else
#line 55
    g_extraOptionsScreen->open = 1;
#endif
}

void Menu_ScrollOptionsKeypad(void) {
    s32 currentMode;
    MenuWidget *scrollingPad;
    MenuWidget *wrappedPad;
    MenuWidget *textRow;
#if __SIZEOF_POINTER__ > 4
    currentMode = GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->mode - 1;
#else
#line 63
    currentMode = g_extraOptionsScreen->mode - 1;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->mode = currentMode;
#else
#line 64
    g_extraOptionsScreen->mode = currentMode;
#endif
    if (currentMode <= 0) {
#if __SIZEOF_POINTER__ > 4
#if defined(VERSION_DE)
        textRow = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), 946);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
        textRow = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), 952);
#elif defined(VERSION_EU_X)
        textRow = Node_FindWidgetByResourceId(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->window, void *), 956);
#endif
#else
#line 66
#if defined(VERSION_DE)
        textRow = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, 946);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
        textRow = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, 952);
#elif defined(VERSION_EU_X)
        textRow = Node_FindWidgetByResourceId(g_extraOptionsScreen->window, 956);
#endif
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
        scrollingPad = GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->pad, MenuWidget *);
#else
#line 73
        scrollingPad = g_extraOptionsScreen->pad;
#endif
#line 74
        scrollingPad->y = (u16) (scrollingPad->y - 1);
#if __SIZEOF_POINTER__ > 4
        wrappedPad = GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->pad, MenuWidget *);
#else
#line 75
        wrappedPad = g_extraOptionsScreen->pad;
#endif
#line 76
        if (((s16) wrappedPad->y + textRow->height) < 0) {
            wrappedPad->y = 2U;
            Menu_AdvanceTextRows();
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->mode = 1;
#else
#line 80
        g_extraOptionsScreen->mode = 1;
#endif
    }
}

s32 Menu_DestroyExtraOptionsMenu(void) {
#if RAGE_NATIVE_SETTINGS
    NativeOptions_DetachCheatsRows();
#endif
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *));
#else
#line 85
    Cache_FreeMemory(g_extraOptionsScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_extraOptionsScreen, 0);
#else
#line 86
    g_extraOptionsScreen = 0;
#endif
    return 0;
}

s32 Menu_UpdateExtraOptionsMenu(void) {
#if __SIZEOF_POINTER__ > 4
    switch (SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->title, void *))) {
#else
#line 91
    switch (SmpSlider_GetTransitionMode(GUEST_PTR(g_extraOptionsScreen->dialog, void *))) {
#endif
    case 3:
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->open == 0) {
#else
#line 93
        if (g_extraOptionsScreen->open == 0) {
#endif
            Menu_ScrollOptionsKeypad();
            return 0;
        }
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
        NativeOptions_UpdateCheatsRows(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->title, void *));
#else
        NativeOptions_UpdateCheatsRows(GUEST_PTR(g_extraOptionsScreen->dialog, void *));
#endif
#endif
        if (g_combinedControllerProfile.buttons != 0x433) {
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->confirmed = 1;
#else
#line 100
        g_extraOptionsScreen->confirmed = 1;
#endif
        Menu_RefreshExtraOptionLocks();
        return 0;
    case 4:
        MarkMenuEventHandled();
#if RAGE_NATIVE_SETTINGS
#if __SIZEOF_POINTER__ > 4
        if (NativeOptions_HoldCheatsLeave(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->title, void *)))
            return 0;
#else
        if (NativeOptions_HoldCheatsLeave(GUEST_PTR(g_extraOptionsScreen->dialog, void *)))
            return 0;
#endif
        if (Menu_GetPreviousScreenOwner(0) >= 0) {
            Menu_ReturnToPreviousScreen();
            return 0;
        }
#endif
        SmXlate_SwitchScreen(3);
        return 0;
    }
    return 0;
}
