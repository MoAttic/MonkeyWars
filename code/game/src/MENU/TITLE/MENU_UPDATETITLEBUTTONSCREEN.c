#include "COMMON/MENUSELECTIONMESSAGE.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "stddef.h"
#include "TYPES.H"
#include "RESMGR/X_PLUS.H"
#include "include_asm.h"

/* 804379C8_2.CPP */
extern void *g_titleButtonScreen;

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


#include "COMMON/PROFILE_FIELDS.H"
#define g_profileModeOnePlayedLevels ((char *)(ProfileStorage() + 0x7e))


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
    transitionModeResult = SmpSlider_GetTransitionMode(((void *)(((ChoiceMenuState *)(g_titleButtonScreen))->slider)));
#line 55
    switch (transitionModeResult) { /* irregular */
    case 3:
        transitionCountdown = ((ChoiceMenuState *)(g_titleButtonScreen))->transitionTimer - 1;
        ((ChoiceMenuState *)(g_titleButtonScreen))->transitionTimer = transitionCountdown;
        if (transitionCountdown <= 0) {
            listCursor = ((ChoiceMenuCellView *)(((ChoiceMenuState *)(g_titleButtonScreen))->transitionCell));
#line 61
            listCursor->transitionTimer = (u16) (listCursor->transitionTimer - 1);
            listSelection = ((ChoiceMenuCellView *)(((ChoiceMenuState *)(g_titleButtonScreen))->transitionCell));
#line 63
            if (((s16) listSelection->transitionTimer + listSelection->transitionDuration) < 0) {
                listSelection->transitionTimer = (u16) ((struct ChoiceMenuCellView *)(((struct ObjMenuUpdateSixChoiceMenu *)(((ChoiceMenuState *)(g_titleButtonScreen))->slider))->transitionCell))->transitionDuration;
#line 65
            }
            ((ChoiceMenuState *)(g_titleButtonScreen))->transitionTimer = transitionModeResult;
        }
block_10:
        return 0;
    case 4:
        MarkMenuEventHandled();
        nextScreen = ((ChoiceMenuState *)(g_titleButtonScreen))->nextScreen;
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
    state = ((ChoiceMenuState *)(g_titleButtonScreen));
    state->nextScreen = -1;
    SmpSlider_SetTransitionMode(((void *)(state->slider)), 2);
#line 91
    return 0;
}

s32 Menu_HandleTitleButtonChoice(void) {
    s32 choice;

    MarkMenuEventHandled();
    choice = Menu_GetFocusedElementId();
    switch (choice) {
    case TITLE_BUTTON_CHOICE_CLEAR_PENDING_SCREEN:
        ((ChoiceMenuState *)(g_titleButtonScreen))->nextScreen = -1;
        break;
    case TITLE_BUTTON_CHOICE_RESET_PLAYED_LEVELS:
        ((ChoiceMenuState *)(g_titleButtonScreen))->nextScreen = 7;
        XPlus_FillMemory(g_profileModeOnePlayedLevels, 0, 5);
        break;
    }
    SmpSlider_SetTransitionMode(((void *)(((ChoiceMenuState *)(g_titleButtonScreen))->slider)), 2);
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
