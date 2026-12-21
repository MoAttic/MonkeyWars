#include "PORT/STORAGE_VIEW.H"
#include <stddef.h>
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_MENUREPLY.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/MENUSELECTIONMESSAGE.H"
#include "TYPES.H"
#include "ACHIEVE/ACHIEVE_ADVANCERESULTMODELPREVIEW.H"
#include "ACHIEVE/CPLAYERPREVIEW_RESETSELECTIONMESSAGESTATE.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "FRONTEND/MENUIMAGE.H"

/* Resets three words of the object g_resultsModelPreviewScreen points to: the words at 0x9C and 0xB0 to -1 and
   the word at 0x188 to zero. */




/* Releases the object g_resultsModelPreviewScreen holds through Cache_FreeMemory, clears g_resultsModelPreviewScreen and returns zero. */



/* Handles event 1 on the screen g_resultsModelPreviewScreen: unless Frontend_GetMenuImageState reports its menu in state 1 it
   calls Achieve_AdvanceResultModelPreview; otherwise it advances the menu with Frontend_DrawMenuImage and Frontend_AdvanceMenuImageTransition and,
   once Frontend_GetMenuImageState reports 2, acts on the choice at 0x1C: choice 0 calls MarkMenuEventHandled, clears
   g_resultReplayPending and g_resultExitPending and leaves through SmXlate_SwitchScreen for screen 0xA unless g_campaignCompletionMenuEnabled is 1
   and g_selectedLevelId is at least 35, in which case it leaves for screen 7 when option g_gameControllerMode is 1
   and screen 3 otherwise; choice 1 calls Frontend_RequestScreenMode_AchieveUpdateresultsscreen(0), shows the window argument, stops the
   objects at g_frontendScreenStatus and 0x48 before it, releases g_world_AchieveUpdateresultsscreen through Scene_LoadLevelResources and sets the
   word at 0x17F0 of g_frontendScreenStatus to 8. Returns zero. Adapted from Frontend_UpdateMatchResultsTransition with the option cases written in the order that reproduces the
   cartridge's decision tree. */










#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_resultsModelPreviewScreen;
#else
#line 51
extern GUEST_PTR_FIELD(void *) g_resultsModelPreviewScreen;
#define g_resultsModelPreviewScreen STORAGE_VIEW(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)
#endif

extern void Frontend_DrawMenuImage(struct MenuRules *);




extern void Widget_SetWidgetFlag08(void *, s32);






/* Runs the screen g_resultsModelPreviewScreen each frame until stage 1 of g_selectionMessageStage: on its first frame it marks
   the word at 0x90, passes 0x272 to Menu_SetFocusedElement, or 0x273 when Widget_ListHasFlag100_AchieveUpdateresultsscreen
   reports zero for item 0x273 of the window argument, also 0x272 when g_campaignCompletionMenuEnabled is clear, and calls Tsmos_ActivateControllerState; then, once the
   reply pair ending at g_selectionMessageReply.ready is marked, it clears the mark and either hides the item at 0x24,
   clears the word at 0x1C0, calls MarkMenuEventHandled and leaves through SmXlate_SwitchScreen with the reply,
   or for a reply of -1 shows the item again and sets 0x1C0 to one. Returns zero. Written from the
   assembly; the conditional tests the zero case first. */


extern void *Node_FindWidgetByResourceId(void *, s32);

extern s32 Widget_ListHasFlag100(void *);



void CPlayerPreview_ResetSelectionMessageState(void) {
#if __SIZEOF_POINTER__ > 4
    struct SelectionMessageScreen *state = GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *);
#else
#line 81
    struct SelectionMessageScreen *state = g_resultsModelPreviewScreen;
#endif

    state->first = -1;
    state->second = -1;
    state->third = 0;
}

s32 CPlayerPreview_CloseSelectionMessageScreen(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *));
#else
#line 89
    Cache_FreeMemory(g_resultsModelPreviewScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_resultsModelPreviewScreen, 0);
#else
#line 90
    g_resultsModelPreviewScreen = 0;
#endif
    return 0;
}

/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Achieve_ResultScreenReturnZero(void) {
    return 0;
}

s32 Achieve_UpdateResultsScreen(void *window, void *unused1, s32 event) {
    s32 state;
    char *object;
    s32 next;

    if (event != 1) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    state = Frontend_GetMenuImageState((Shared_OptionsScreen *)&GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->rules);
#else
#line 108
    state = Frontend_GetMenuImageState((Shared_OptionsScreen *)&g_resultsModelPreviewScreen->rules);
#endif
    if (state == event) {
#if __SIZEOF_POINTER__ > 4
        Frontend_DrawMenuImage(&GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->rules);
#else
#line 110
        Frontend_DrawMenuImage(&g_resultsModelPreviewScreen->rules);
#endif
#if __SIZEOF_POINTER__ > 4
        Frontend_AdvanceMenuImageTransition(&GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->rules);
#else
#line 111
        Frontend_AdvanceMenuImageTransition(&g_resultsModelPreviewScreen->rules);
#endif
#if __SIZEOF_POINTER__ > 4
        if (Frontend_GetMenuImageState((Shared_OptionsScreen *)&GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->rules) != 2) {
#else
#line 112
        if (Frontend_GetMenuImageState((Shared_OptionsScreen *)&g_resultsModelPreviewScreen->rules) != 2) {
#endif
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->rules.locked != 0) {
#else
#line 115
        if (g_resultsModelPreviewScreen->rules.locked != 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->rules.locked != state) {
#else
#line 116
            if (g_resultsModelPreviewScreen->rules.locked != state) {
#endif
                return 0;
            }
            Frontend_RequestScreenMode(0);
            Widget_SetWidgetFlag08(window, 1);
            object = &g_frontendScreenStatus;
            Pools_ResetActorPools(object, 0);
            Player_InitializePlayerPool(object - ((ptrdiff_t)offsetof(Shared_MenuData, object)), 0, 0);
            Scene_LoadLevelResources(&g_world, 0, 0);
            ((MatchMenuObjects *)(object))->transition = 8;
        } else {
            MarkMenuEventHandled();
            g_resultReplayPending = 0;
            g_resultExitPending = 0;
            if (g_campaignCompletionMenuEnabled == state && g_selectedLevelId >= 35) {
                switch (g_gameSettings.controllerMode) {
                case 4:
                    next = 3;
                    break;
                default:
                    next = 3;
                    break;
                case 1:
                    next = 7;
                    break;
                case 3:
                    next = 3;
                    break;
                }
            } else {
                next = 10;
            }
            SmXlate_SwitchScreen(next);
            return 0;
        }
    } else {
        Achieve_AdvanceResultModelPreview();
    }
    return 0;
}

s32 Achieve_UpdateResultSelectionMessage(void *window) {
    s32 *pair;
    s32 marked;
    if (g_selectionMessageStage > 0) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->started == 0) {
#else
#line 163
    if (g_resultsModelPreviewScreen->started == 0) {
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->started = 1;
#else
#line 164
        g_resultsModelPreviewScreen->started = 1;
#endif
#if defined(VERSION_DE)
        Menu_SetFocusedElement(Widget_ListHasFlag100(Node_FindWidgetByResourceId(window, 623)) == 0 ? 623 : 622);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
        Menu_SetFocusedElement(Widget_ListHasFlag100(Node_FindWidgetByResourceId(window, 627)) == 0 ? 627 : 626);
#elif defined(VERSION_EU_X)
        Menu_SetFocusedElement(Widget_ListHasFlag100(Node_FindWidgetByResourceId(window, 632)) == 0 ? 632 : 631);
#endif
        if (g_gameSettings.counters.humanWon == 0) {
#if defined(VERSION_DE)
            Menu_SetFocusedElement(622);
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
            Menu_SetFocusedElement(626);
#elif defined(VERSION_EU_X)
            Menu_SetFocusedElement(631);
#endif
        }
        Tsmos_ActivateControllerState();
    }
    pair = &g_selectionMessageReply.ready;
    marked = pair[0];
    if (marked == 1) {
        pair[0] = 0;
        if (pair[-1] != -1) {
#if __SIZEOF_POINTER__ > 4
            Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->item, void *), 0);
#else
#line 188
            Widget_SetWidgetFlag08(g_resultsModelPreviewScreen->item, 0);
#endif
#line 189
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->busy = 0;
#else
#line 189
            g_resultsModelPreviewScreen->busy = 0;
#endif
            MarkMenuEventHandled();
            SmXlate_SwitchScreen(pair[-1]);
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        Widget_SetWidgetFlag08(GUEST_GET(GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->item, void *), 1);
#else
#line 194
        Widget_SetWidgetFlag08(g_resultsModelPreviewScreen->item, 1);
#endif
#line 195
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->busy = marked;
#else
#line 195
        g_resultsModelPreviewScreen->busy = marked;
#endif
    }
    return 0;
}

#if defined(VERSION_DE)
enum { MSG_BACK = 623, MSG_HIDE = 622, MSG_LEAVE = 627 };
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
enum { MSG_BACK = 627, MSG_HIDE = 626, MSG_LEAVE = 631 };
#else
enum { MSG_BACK = 632, MSG_HIDE = 631, MSG_LEAVE = 636 };
#endif
extern void PAKInterface_SetScreenPhase(s32);
extern void Frontend_StartMenuImageTransition(void *);

s32 Achieve_HandleResultsMenuChoice(void) {
    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    if (Frontend_GetMenuImageState((Shared_OptionsScreen *)&GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->rules) != 1) {
#else
#line 212
    if (Frontend_GetMenuImageState((Shared_OptionsScreen *)&g_resultsModelPreviewScreen->rules) != 1) {
#endif
        g_frontendScreenStatus.status[7] = 0;
        switch (Menu_GetFocusedElementId()) {
        case MSG_HIDE:
#if __SIZEOF_POINTER__ > 4
            Frontend_StartMenuImageTransition(GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *));
#else
#line 216
            Frontend_StartMenuImageTransition(g_resultsModelPreviewScreen);
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_resultsModelPreviewScreen, struct SelectionMessageScreen *)->rules.locked = 0;
#else
#line 217
            g_resultsModelPreviewScreen->rules.locked = 0;
#endif
            break;
        case MSG_BACK:
            PAKInterface_SetScreenPhase(5);
            SmXlate_SwitchScreen(19);
            return 0;
        case MSG_LEAVE:
            Random_SetMenuChoiceResult(33);
            break;
        default:
            return 0;
        }
        return 0;
    }
    return 0;
}

