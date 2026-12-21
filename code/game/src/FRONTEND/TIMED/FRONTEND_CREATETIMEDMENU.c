#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "FRONTEND/FRONTEND_DISPATCHCONFIRMATIONEVENT.H"
#include "COMMON/LONE/RESIDENT_CHOICE_SCREEN.H"
#include "PORT/UI_OPTIONS.H"

/* 8042E080_86.CPP */
/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_confirmationMenuEventIds, an actor kind at g_confirmationMenuEventActorKinds and a handler at g_confirmationMenuEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from ENG_DispatchNumericWidgetEvent. */

typedef s32 (*ConfirmationMenuEventHandler)(void *, s32, s32, s32, s32);

extern FieldRow g_confirmationMenuEventIds[];
extern FieldRow g_confirmationMenuEventActorKinds[];
extern ConfirmationMenuEventHandler g_confirmationMenuEventHandlers;

s32 Frontend_DispatchConfirmationEvent(void *eventTarget, s32 eventId, s32 eventCode, s32 eventValue, s32 repeatCount) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_confirmationMenuEventTable;

    if (((uintptr_t)(row->handler))!= 0) {
#line 24
        do {
            if (row->event == eventId) {
                actor = eventTarget;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
                    return ((ResidentEventHandler)(row->handler))(eventTarget, eventId, eventCode, eventValue, repeatCount);
#line 30
                }
            }
            row++;
        } while (((uintptr_t)(row->handler))!= 0);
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

#if defined(VERSION_DE)
enum { PAUSE_RESTART_PANEL_ID = 977 };
#elif defined(VERSION_EU_X)
enum { PAUSE_RESTART_PANEL_ID = 987 };
#else
enum { PAUSE_RESTART_PANEL_ID = 983 };
#endif

s32 Frontend_CreateTimedMenu(struct Pair14 *window) {
    ((g_residentChoiceScreen) = (Cache_AllocateMemory(28)));
    Tsmos_ActivateControllerState();
    Frontend_InitMenuImage(((void *)(g_residentChoiceScreen)), 103, 0, 0, 0);
    if (Frontend_GetScreenMode() == 1) {
        window->first = 98;
        window->second = 69;
    } else if (Frontend_GetScreenMode() == 2) {
        window->first = 105;
    }
    UI_Options_TagFullTargetBackdrop(window, PAUSE_RESTART_PANEL_ID);
    return 0;
}
