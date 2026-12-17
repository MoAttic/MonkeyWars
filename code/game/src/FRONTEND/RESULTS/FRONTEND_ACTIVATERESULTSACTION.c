#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/ENTRYRECAT6C.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/MENULISTSCREEN.H"
#include "FRONTEND/SCENARIO_RESULT_ROWS.H"
#include "FRONTEND/FRONTEND_DISPATCHRESULTSEVENT.H"
#include "FRONTEND/PAKINTERFACE_SETSCREENPHASE.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#ifdef RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_matchResultBadgeScreen;
#else
#line 18
extern MatchScoreScreen *g_matchResultBadgeScreen;
#endif

/* Handles the answer on the screen g_matchResultBadgeScreen. */





extern void MarkMenuEventHandled(void);

extern s32 Frontend_GetMenuImageState(void *);

#if __SIZEOF_POINTER__ > 4
extern s16 Menu_GetFocusedElementId(void);
#else
#line 35
extern short Menu_GetFocusedElementId(void);
#endif

extern void Frontend_StartMenuImageTransition(void *);



extern void SmXlate_SwitchScreen(s32);

/* When the fourth argument is one, calls MarkMenuEventHandled and, while the counter at offset 0xE8 of
   the object g_matchResultBadgeScreen points to is positive, decrements it and calls ScenarioSetup_FillResultRows. Returns zero. */





/* When the fourth argument is one, calls MarkMenuEventHandled and, while the position at offset 0xE8 of
   the object g_matchResultBadgeScreen points to is more than four below the limit at 0xEC, advances it and calls
   ScenarioSetup_FillResultRows. Returns zero. */




/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_resultsEventIds, an actor kind at g_resultsEventKinds and a handler at g_resultsEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*ResultsEventHandler)(void *, s32, s32, s32, s32);



extern ResultsEventHandler g_resultsEventHandlers;

extern unsigned char g_simpleObjectPauseState[];
#define g_simpleObjectPauseState STORAGE_VIEW(g_simpleObjectPauseState, s32) /* MIXED Frontend_ActivateResultsAction */
s32 Frontend_ActivateResultsAction(void) {
    s32 *paused;
    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    if (Frontend_GetMenuImageState(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreen *)) == 1) {
#else
#line 64
    if (Frontend_GetMenuImageState(g_matchResultBadgeScreen) == 1) {
#endif
        return 0;
    }
    paused = &g_simpleObjectPauseState;
    *paused = 0;
    switch (Menu_GetFocusedElementId()) {
#if defined(VERSION_DE)
    case 565 - 2:
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    case 569 - 2:
#elif defined(VERSION_EU_X)
    case 574 - 2:
#endif
        if (((u8 *)paused)[-(((char *)&((Shared_MenuData *)0)->pause - (char *)0) - ((char *)&((Shared_MenuData *)0)->game.controllerMode - (char *)0))] == 0) {
#if __SIZEOF_POINTER__ > 4
            Frontend_StartMenuImageTransition(GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreen *));
#else
#line 78
            Frontend_StartMenuImageTransition(g_matchResultBadgeScreen);
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreen *)->active = 0;
#else
#line 79
            g_matchResultBadgeScreen->active = 0;
#endif
        } else {
            g_resultReplayPending = 0;
            g_resultExitPending = 0;
            SmXlate_SwitchScreen(15);
        }
        break;
#if defined(VERSION_DE)
    case 565 - 1:
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    case 569 - 1:
#elif defined(VERSION_EU_X)
    case 574 - 1:
#endif
        PAKInterface_SetScreenPhase(5);
        SmXlate_SwitchScreen(19);
        break;
#if defined(VERSION_DE)
    case 565 + 3:
#elif defined(VERSION_EU) || defined(VERSION_US) || defined(VERSION_US_REV1)
    case 569 + 3:
#elif defined(VERSION_EU_X)
    case 574 + 3:
#endif
        if (ScenarioSetup_IsCupSelected() == 1) {
            Random_SetMenuChoiceResult(33);
            return 0;
        }
        if (((u8 *)paused)[-(((char *)&((Shared_MenuData *)0)->pause - (char *)0) - ((char *)&((Shared_MenuData *)0)->game.controllerMode - (char *)0))] == 0) {
#ifdef RAGE_NATIVE_SETTINGS
            SmXlate_SwitchScreen(Menu_ResolveMatchExitScreen(20));
#else
            SmXlate_SwitchScreen(20);
#endif
        } else {
            SmXlate_SwitchScreen(15);
        }
        break;
    default:
        return 0;
    }
    return 0;
}

s32 Frontend_ConsumeResultsEvent(void) {
    MarkMenuEventHandled();
    return 0;
}

s32 Frontend_ScrollResultsBackward(void *first, void *second, void *third, s32 fourth) {
    MatchScoreScreen *state;

    if (fourth == 1) {
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        state = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreen *);
#else
#line 129
        state = g_matchResultBadgeScreen;
#endif
        if (state->first > 0) {
            state->first--;
            ScenarioSetup_FillResultRows();
            return 0;
        }
    }
    return 0;
}

s32 Frontend_ScrollResultsForward(void *first, void *second, void *third, s32 fourth) {
    MatchScoreScreen *state;
    s32 position;

    if (fourth == 1) {
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        state = GUEST_GET(g_matchResultBadgeScreen, MatchScoreScreen *);
#else
#line 145
        state = g_matchResultBadgeScreen;
#endif
        position = state->first;
        if (position + 4 < state->count) {
            state->first = position + 1;
            ScenarioSetup_FillResultRows();
            return 0;
        }
    }
    return 0;
}

s32 Frontend_DispatchResultsEvent(void *eventObject, s32 eventId, s32 eventPayload, s32 eventValue, s32 eventExtra) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_resultsEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 161
    if (row->handler != 0) {
#endif
#line 162
        do {
            if (row->event == eventId) {
                actor = eventObject;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(eventObject, eventId, eventPayload, eventValue, eventExtra);
#else
#line 167
                    return row->handler(eventObject, eventId, eventPayload, eventValue, eventExtra);
#endif
#line 168
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 171
        } while (row->handler != 0);
#endif
#line 172
    }
    return 0;
}

#if defined(VERSION_DE)
unsigned int func_8042D9E8_de_padding_1939E8[2] = {
    0x8C6313D0, 0x00402021,
};
#endif
