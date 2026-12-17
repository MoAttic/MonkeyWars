#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "FRONTEND/FRONTEND_DISPATCHCONFIRMATIONEVENT.H"
#include "COMMON/LONE/RESIDENT_CHOICE_SCREEN.H"
#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif

/* 8042E080_86.CPP */
/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_confirmationMenuEventIds, an actor kind at g_confirmationMenuEventActorKinds and a handler at g_confirmationMenuEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*ConfirmationMenuEventHandler)(void *, s32, s32, s32, s32);

extern FieldRow g_confirmationMenuEventIds[];
extern FieldRow g_confirmationMenuEventActorKinds[];
extern ConfirmationMenuEventHandler g_confirmationMenuEventHandlers;

s32 Frontend_DispatchConfirmationEvent(void *eventTarget, s32 eventId, s32 eventCode, s32 eventValue, s32 repeatCount) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_confirmationMenuEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 23
    if (row->handler != 0) {
#endif
#line 24
        do {
            if (row->event == eventId) {
                actor = eventTarget;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(eventTarget, eventId, eventCode, eventValue, repeatCount);
#else
#line 29
                    return row->handler(eventTarget, eventId, eventCode, eventValue, repeatCount);
#endif
#line 30
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 33
        } while (row->handler != 0);
#endif
#line 34
    }
    return 0;
}

/* 8042E080_87.CPP */
/* Builds screen state g_residentChoiceScreen: allocates its 0x1C bytes, resets through Tsmos_ActivateControllerState and opens
   it as page 0x67 through Frontend_InitMenuImage; then places the given window at 0x62, 0x45 in mode 1 of
   Frontend_GetCurrentVideoModeIndex_de, or at x 0x69 in mode 2. Returns zero. */

extern void *Cache_AllocateMemory(s32 size);
extern void Tsmos_ActivateControllerState(void);
extern void Frontend_InitMenuImage(void *, s32, s32, s32, s32);
extern s32 Frontend_GetScreenMode(void);

#if RAGE_NATIVE_SETTINGS
#if defined(VERSION_DE)
enum { PAUSE_RESTART_PANEL_ID = 977 };
#elif defined(VERSION_EU_X)
enum { PAUSE_RESTART_PANEL_ID = 987 };
#else
enum { PAUSE_RESTART_PANEL_ID = 983 };
#endif
#endif

s32 Frontend_CreateTimedMenu(struct Pair14 *window) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_residentChoiceScreen, Cache_AllocateMemory(28));
#else
#line 49
    g_residentChoiceScreen = Cache_AllocateMemory(28);
#endif
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    Frontend_InitMenuImage(GUEST_GET(g_residentChoiceScreen, void *), 103, 0, 0, 0);
#else
#line 51
    Frontend_InitMenuImage(g_residentChoiceScreen, 103, 0, 0, 0);
#endif
    if (Frontend_GetScreenMode() == 1) {
        window->first = 98;
        window->second = 69;
    } else if (Frontend_GetScreenMode() == 2) {
        window->first = 105;
    }
#if RAGE_NATIVE_SETTINGS
    NativeOptions_TagFullTargetBackdrop(window, PAUSE_RESTART_PANEL_ID);
#endif
    return 0;
}
