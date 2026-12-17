#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SCREEN.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "MENU/MENU_REQUESTOPTIONSSCREEN22.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "FRONTEND/FRONTEND_DISPATCHPAUSEMENUEVENT.H"
#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif

/* 8042E080_78.CPP */
#if defined(VERSION_EU_X)
enum { START_MATCH = 67, RETURN_MENU = 62, WAIT_SHORT = 66, WAIT_LONG = 64 };
#else
enum { START_MATCH = 64, RETURN_MENU = 60, WAIT_SHORT = 65, WAIT_LONG = 62 };
#endif

/* Handles the menu message Menu_GetFocusedElementId reports after MarkMenuEventHandled: 0x40 clears g_simpleObjectPauseState and
   calls Tsmos_RequestFrontendShutdown and SoundElement_DisableMusicGainOverride; 0x3C clears g_simpleObjectPauseState and calls Menu_RequestOptionsScreen22; 0x41 and
   0x3E wait 0x1F and 0x20 through SmXlate_SwitchScreen. Returns zero. */
extern void Tsmos_RequestFrontendShutdown(void);
extern void SoundElement_DisableMusicGainOverride(void);

extern void SmXlate_SwitchScreen(s32);

s32 Frontend_ActivatePauseMenuAction(void) {
    s32 time;

    MarkMenuEventHandled();
    switch (Menu_GetFocusedElementId()) {
    case START_MATCH:
        g_gameSession.clockPaused = 0;
        Tsmos_RequestFrontendShutdown();
        SoundElement_DisableMusicGainOverride();
        return 0;
    case RETURN_MENU:
        g_gameSession.clockPaused = 0;
        Menu_RequestOptionsScreen22();
        return 0;
    case WAIT_SHORT:
        time = 31;
        goto wait;
    case WAIT_LONG:
        time = 32;
    wait:
        SmXlate_SwitchScreen(time);
        return 0;
    }
    return 0;
}

/* 8042E080_79.CPP */
/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_pauseMenuEventIds, an actor kind at g_pauseMenuEventActorKinds and a handler at g_pauseMenuEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*PauseMenuEventHandler)(void *, s32, s32, s32, s32);

extern FieldRow g_pauseMenuEventIds[];
extern FieldRow g_pauseMenuEventActorKinds[];
extern PauseMenuEventHandler g_pauseMenuEventHandlers;

s32 Frontend_DispatchPauseMenuEvent(void *eventTarget, s32 eventId, s32 eventCode, s32 eventValue, s32 repeatCount) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_pauseMenuEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 67
    if (row->handler != 0) {
#endif
#line 68
        do {
            if (row->event == eventId) {
                actor = eventTarget;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(eventTarget, eventId, eventCode, eventValue, repeatCount);
#else
#line 73
                    return row->handler(eventTarget, eventId, eventCode, eventValue, repeatCount);
#endif
#line 74
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 77
        } while (row->handler != 0);
#endif
#line 78
    }
    return 0;
}

/* 8042E080_80.CPP */
/* Builds screen state g_pauseTimedMenu as Frontend_CreateTimedMenu builds g_residentChoiceScreen: allocates its 0x20 bytes,
   resets through Tsmos_ActivateControllerState, sets its selection at 0x1C to -1 and opens it as page 0x67 through
   Frontend_InitMenuImage; then places the given window at 0x62, 0x45 in mode 1 of Frontend_GetCurrentVideoModeIndex_de, or at x
   0x69 in mode 2. Returns zero. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_pauseTimedMenu;
#else
#line 106
extern struct MenuRules *g_pauseTimedMenu;
#endif
extern void *Cache_AllocateMemory(s32 size);
extern void Tsmos_ActivateControllerState(void);
extern void Frontend_InitMenuImage(struct MenuRules *, s32, s32, s32, s32);
extern s32 Frontend_GetScreenMode(void);

#if RAGE_NATIVE_SETTINGS
#if defined(VERSION_DE)
enum { PAUSE_QUIT_PANEL_ID = 972 };
#elif defined(VERSION_EU_X)
enum { PAUSE_QUIT_PANEL_ID = 982 };
#else
enum { PAUSE_QUIT_PANEL_ID = 978 };
#endif
#endif

s32 Frontend_CreatePauseConfirmation(struct Pair14 *window) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_pauseTimedMenu, Cache_AllocateMemory(32));
#else
#line 113
    g_pauseTimedMenu = Cache_AllocateMemory(32);
#endif
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_pauseTimedMenu, struct MenuRules *)->locked = -1;
#else
#line 115
    g_pauseTimedMenu->locked = -1;
#endif
#if __SIZEOF_POINTER__ > 4
    Frontend_InitMenuImage(GUEST_GET(g_pauseTimedMenu, struct MenuRules *), 103, 0, 0, 0);
#else
#line 116
    Frontend_InitMenuImage(g_pauseTimedMenu, 103, 0, 0, 0);
#endif
    if (Frontend_GetScreenMode() == 1) {
        window->first = 98;
        window->second = 69;
    } else if (Frontend_GetScreenMode() == 2) {
        window->first = 105;
    }
#if RAGE_NATIVE_SETTINGS
    NativeOptions_TagFullTargetBackdrop(window, PAUSE_QUIT_PANEL_ID);
#endif
    return 0;
}
