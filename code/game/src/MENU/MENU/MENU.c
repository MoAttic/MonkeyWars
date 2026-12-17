#include "include_asm.h"
#include "COMMON/NUMBERPADSCREEN.H"
#include "COMMON/CHEATCODE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "MENU/STATE.H"
#include "TYPES.H"

/* 80406A88_5.CPP */
#if defined(VERSION_EU_X)
#include "COMMON/SCREEN.H"

s32 Menu_HandleEuxExtraOptionsChoice(void) {
    s32 message;
    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->open == 0) {
#else
#line 15
    if (g_extraOptionsScreen->open == 0) {
#endif
        Menu_ShowExtraOptionsPanel();
    } else {
        message = Menu_GetFocusedElementId();
        switch (message) {
        case 954:
#if __SIZEOF_POINTER__ > 4
            SmpSlider_SetTransitionMode(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct NumberPadScreen *)->title, void *), 2);
#else
#line 21
            SmpSlider_SetTransitionMode(g_extraOptionsScreen->dialog, 2);
#endif
            Menu_ApplyExtraOptionFlags();
            break;
        case 946:
            Menu_OpenOptionsKeypad();
            break;
        }
    }
    return 0;
}
#endif

/* 80408AC4_23.CPP */
#if defined(VERSION_DE)
#if defined(VERSION_DE)
enum { menu_id_3ac = 934, menu_id_3b6 = 944 };
#endif

/* After MarkMenuEventHandled, opens screen g_extraOptionsScreen through Menu_ShowExtraOptionsPanel while its word at 0x34 is
   zero; otherwise handles the menu message Menu_GetFocusedElementId reports: menu_id_3ac closes the screen's first
   word through SmpSlider_SetTransitionMode with 2 and calls Menu_ApplyExtraOptionFlags, and menu_id_3b6 calls Menu_OpenOptionsKeypad.
   Returns zero. */

extern void MarkMenuEventHandled(void);

extern s16 Menu_GetFocusedElementId(void);

/* Calls MarkMenuEventHandled, then Menu_ShowExtraOptionsPanel when the word at offset 0x34 of the object g_extraOptionsScreen
   points to is clear, or SmpSlider_SetTransitionMode on its first word with 2 and Menu_ApplyExtraOptionFlags otherwise.
   Returns zero. */

extern void MarkMenuEventHandled(void);

s32 Menu_HandleGermanExtraOptionsChoice(void) {
#if __SIZEOF_POINTER__ > 4
    extern s32 SmpSlider_GetTransitionMode(void *);
    extern void SmpSlider_SetTransitionMode(void *, s32);
    extern N64cGuestPtr g_extraOptionsScreen;
#else
    extern s32 SmpSlider_GetTransitionMode(s32);
    extern void SmpSlider_SetTransitionMode(s32, s32);
#line 57
    extern struct RecordFrontendSetPreviewModel *g_extraOptionsScreen;
#endif
#if __SIZEOF_POINTER__ > 4
    if (SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct StateMenuConfirmGermanExtraOptions *)->first, void *)) != 3) {
#else
#line 58
    if (SmpSlider_GetTransitionMode(g_extraOptionsScreen->count) != 3) {
#endif
        return 0;
    }
    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_extraOptionsScreen, struct StateMenuConfirmGermanExtraOptions *)->ready == 0) {
#else
#line 62
    if (g_extraOptionsScreen->handle == 0) {
#endif
        Menu_ShowExtraOptionsPanel();
    } else {
        switch (Menu_GetFocusedElementId()) {
        case menu_id_3ac:
#if __SIZEOF_POINTER__ > 4
            SmpSlider_SetTransitionMode(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct StateMenuConfirmGermanExtraOptions *)->first, void *), 2);
#else
#line 67
            SmpSlider_SetTransitionMode(g_extraOptionsScreen->count, 2);
#endif
            Menu_ApplyExtraOptionFlags();
            break;
        case menu_id_3b6:
            Menu_OpenOptionsKeypad();
            break;
        }
    }
    return 0;
}

s32 Menu_ConfirmGermanExtraOptions(void) {
    extern s32 SmpSlider_GetTransitionMode(void *);
    extern void SmpSlider_SetTransitionMode(void *, s32);
#if __SIZEOF_POINTER__ > 4
    extern N64cGuestPtr g_extraOptionsScreen;
#else
#line 81
    extern struct StateMenuConfirmGermanExtraOptions *g_extraOptionsScreen;
#endif
    struct StateMenuConfirmGermanExtraOptions *state;

    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    if (SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_extraOptionsScreen, struct StateMenuConfirmGermanExtraOptions *)->first, void *)) != 3) {
#else
#line 85
    if (SmpSlider_GetTransitionMode(g_extraOptionsScreen->first) != 3) {
#endif
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_extraOptionsScreen, struct StateMenuConfirmGermanExtraOptions *);
#else
#line 88
    state = g_extraOptionsScreen;
#endif
    if (state->ready == 0) {
        Menu_ShowExtraOptionsPanel();
    } else {
#if __SIZEOF_POINTER__ > 4
        SmpSlider_SetTransitionMode(GUEST_GET(state->first, void *), 2);
#else
        SmpSlider_SetTransitionMode(state->first, 2);
#endif
        Menu_ApplyExtraOptionFlags();
    }
    return 0;
}
#endif
