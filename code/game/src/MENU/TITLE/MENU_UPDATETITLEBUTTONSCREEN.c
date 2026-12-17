#include "COMMON/MENUSELECTIONMESSAGE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "stddef.h"
#include "TYPES.H"
#include "RESMGR/X_PLUS.H"
#include "include_asm.h"

/* 804379C8_2.CPP */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_titleButtonScreen;
#else
#line 9
extern ChoiceMenuState *g_titleButtonScreen;
#endif

/* Advances a menu selection on its countdown and dispatches the exit action. */
void SmXlate_SwitchScreen(s32);

 /* extern */
void MarkMenuEventHandled(void);

 /* extern */
void Menu_ReturnToPreviousScreen(void);

 /* extern */
s32 SmpSlider_GetTransitionMode(void *);

 /* extern */

/* Calls MarkMenuEventHandled, then sets the word at offset 0x10 of the object g_titleButtonScreen points to to -1 and
   calls SmpSlider_SetTransitionMode on the object's first word with 2, returning zero. */

extern void SmpSlider_SetTransitionMode(void *, s32);

/* Calls MarkMenuEventHandled; when Menu_GetFocusedElementId reports 0x3D0 it sets the word at 0x10 of the menu block
   g_titleButtonScreen points to to 7 and clears five bytes at g_profileModeOnePlayedLevels through XPlus_FillMemory, for 0x3D1 it
   sets that word to -1; then it calls SmpSlider_SetTransitionMode on the block's first word with 2. Returns
   zero. */

extern char g_profileModeOnePlayedLevels[];

extern short Menu_GetFocusedElementId(void);

#if defined(VERSION_DE)
enum { TITLE_BUTTON_CHOICE_RESET_PLAYED_LEVELS = 970, TITLE_BUTTON_CHOICE_CLEAR_PENDING_SCREEN = 971 };
#elif defined(VERSION_EU_X)
enum { TITLE_BUTTON_CHOICE_RESET_PLAYED_LEVELS = 980, TITLE_BUTTON_CHOICE_CLEAR_PENDING_SCREEN = 981 };
#else
enum { TITLE_BUTTON_CHOICE_RESET_PLAYED_LEVELS = 976, TITLE_BUTTON_CHOICE_CLEAR_PENDING_SCREEN = 977 };
#endif

 /* const */
s32 Menu_UpdateTitleButtonScreen(void) {
    s32 nextScreen;
    s32 transitionModeResult;
    s32 transitionCountdown;
    ChoiceMenuCellView *listSelection;
    ChoiceMenuCellView *listCursor;
#if __SIZEOF_POINTER__ > 4
    transitionModeResult = SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->slider, void *));
#else
#line 54
    transitionModeResult = SmpSlider_GetTransitionMode(g_titleButtonScreen->slider);
#endif
#line 55
    switch (transitionModeResult) { /* irregular */
    case 3:
#if __SIZEOF_POINTER__ > 4
        transitionCountdown = GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->transitionTimer - 1;
#else
#line 57
        transitionCountdown = g_titleButtonScreen->transitionTimer - 1;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->transitionTimer = transitionCountdown;
#else
#line 58
        g_titleButtonScreen->transitionTimer = transitionCountdown;
#endif
        if (transitionCountdown <= 0) {
#if __SIZEOF_POINTER__ > 4
            listCursor = GUEST_GET(GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->transitionCell, ChoiceMenuCellView *);
#else
#line 60
            listCursor = g_titleButtonScreen->transitionCell;
#endif
#line 61
            listCursor->transitionTimer = (u16) (listCursor->transitionTimer - 1);
#if __SIZEOF_POINTER__ > 4
            listSelection = GUEST_GET(GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->transitionCell, ChoiceMenuCellView *);
#else
#line 62
            listSelection = g_titleButtonScreen->transitionCell;
#endif
#line 63
            if (((s16) listSelection->transitionTimer + listSelection->transitionDuration) < 0) {
#if __SIZEOF_POINTER__ > 4
                listSelection->transitionTimer = (u16) GUEST_GET(GUEST_GET(GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->slider, struct ObjMenuUpdateSixChoiceMenu *)->transitionCell, struct ChoiceMenuCellView *)->transitionDuration;
#else
#line 64
                listSelection->transitionTimer = (u16) g_titleButtonScreen->slider->transitionCell->transitionDuration;
#endif
#line 65
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->transitionTimer = transitionModeResult;
#else
#line 66
            g_titleButtonScreen->transitionTimer = transitionModeResult;
#endif
        }
block_10:
        return 0;
    case 4:
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        nextScreen = GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->nextScreen;
#else
#line 72
        nextScreen = g_titleButtonScreen->nextScreen;
#endif
        if (nextScreen == -1) {
            Menu_ReturnToPreviousScreen();
            return 0;
        }
        SmXlate_SwitchScreen(nextScreen);
        goto block_10;
    default:
        return 0;
    }
}

s32 Menu_CancelTitleButtonScreen(void) {
    ChoiceMenuState *state;

    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_titleButtonScreen, ChoiceMenuState *);
#else
#line 88
    state = g_titleButtonScreen;
#endif
    state->nextScreen = -1;
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetTransitionMode(GUEST_GET(state->slider, void *), 2);
#else
#line 90
    SmpSlider_SetTransitionMode(state->slider, 2);
#endif
#line 91
    return 0;
}

s32 Menu_HandleTitleButtonChoice(void) {
    s32 choice;

    MarkMenuEventHandled();
    choice = Menu_GetFocusedElementId();
    switch (choice) {
    case TITLE_BUTTON_CHOICE_CLEAR_PENDING_SCREEN:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->nextScreen = -1;
#else
#line 101
        g_titleButtonScreen->nextScreen = -1;
#endif
        break;
    case TITLE_BUTTON_CHOICE_RESET_PLAYED_LEVELS:
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->nextScreen = 7;
#else
#line 104
        g_titleButtonScreen->nextScreen = 7;
#endif
        XPlus_FillMemory(g_profileModeOnePlayedLevels, 0, 5);
        break;
    }
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetTransitionMode(GUEST_GET(GUEST_GET(g_titleButtonScreen, ChoiceMenuState *)->slider, void *), 2);
#else
#line 108
    SmpSlider_SetTransitionMode(g_titleButtonScreen->slider, 2);
#endif
#line 109
    return 0;
}

/* 804389B0_2.CPP */
#if defined(VERSION_EU)
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
extern ResidentEventHandlerEntry g_titleButtonEventTable[];

s32 Menu_DispatchTitleButtonTableEvent(ActorDefinitionHeader *actor, s32 event, s32 eventData0, s32 eventData1, s32 eventData2) {
    s32 index;
    index = 0;
    if (g_titleButtonEventTable[index].handler != 0) {
        do {
            if (g_titleButtonEventTable[index].event == event) {
                if (g_titleButtonEventTable[index].actorKind == actor->character || g_titleButtonEventTable[index].actorKind == 30000) {
                    return g_titleButtonEventTable[index].handler(actor, event, eventData0, eventData1, eventData2);
                }
            }
            index++;
        } while (g_titleButtonEventTable[index].handler != 0);
    }
    return 0;
}
#endif
