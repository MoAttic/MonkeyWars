#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RESERVED_SHARED_DECLARATIONS.H"
#include "TYPES.H"
#include "COMMON/SCREEN.H"
#include "COMMON/GAME_SESSION.H"
#include "FRONTEND/SCREEN.H"
#include "include_asm.h"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "FRONTEND/FRONTEND_DISPATCHRESIDENTACTOREVENT.H"
#include "PORT/NATIVE_OPTIONS.H"

/* 8042E080_91.CPP */
/* Returns zero. Nothing in the cartridge image calls it or stores its address as a word, so it is
   either reached through a pointer built at run time or never used. */
s32 Frontend_IgnorePage67Event(void) {
    return 0;
}

/* 8042E080_92.CPP */
/* Calls MarkMenuEventHandled with the arguments it was given and returns zero. */

s32 Frontend_AcknowledgePage67Event(void) {
    MarkMenuEventHandled();
    return 0;
}

/* 8042E080_93.CPP */
/* Handles the menu message Menu_GetFocusedElementId reports after MarkMenuEventHandled: 0x3D8 clears g_simpleObjectPauseState, calls Tsmos_DeactivateControllerState, then calls Frontend_StartMenuImageTransition on g_residentChoiceScreen when ScenarioSetup_StartRandomCupStage reports non-zero or else Frontend_RequestScreenMode_AchieveUpdateresultsscreen with zero and SmXlate_SwitchScreen with 0x14; 0x3D9 calls SmXlate_SwitchScreen with one. Returns zero.
   Adapted from Frontend_ActivatePauseMenuAction with the message numbers and the arms changed. */
extern GUEST_FIELD(void *) g_residentChoiceScreen;
extern void Tsmos_DeactivateControllerState(void);
extern s32 ScenarioSetup_StartRandomCupStage(void);
extern s32 ScenarioSetup_IsCupSelected(void);
extern void Frontend_StartMenuImageTransition(s32 *record);
extern void SmXlate_SwitchScreen(s32);

#if defined(VERSION_DE)
enum { MENU_PAGE67_START_RANDOM_CUP_STAGE = 978, MENU_PAGE67_SWITCH_SCREEN = 979 };
#elif defined(VERSION_EU_X)
enum { MENU_PAGE67_START_RANDOM_CUP_STAGE = 988, MENU_PAGE67_SWITCH_SCREEN = 989 };
#else
enum { MENU_PAGE67_START_RANDOM_CUP_STAGE = 984, MENU_PAGE67_SWITCH_SCREEN = 985 };
#endif

s32 Frontend_HandlePage67Choice(void) {
    MarkMenuEventHandled();
    switch (Menu_GetFocusedElementId()) {
    case MENU_PAGE67_SWITCH_SCREEN:
        SmXlate_SwitchScreen(1);
        return 0;
    case MENU_PAGE67_START_RANDOM_CUP_STAGE:
        g_gameSession.clockPaused = 0;
        Tsmos_DeactivateControllerState();
        /* A Quickmatch match has no cup and no Skip Map: its row reads Next Match and seats a whole new setup for the
         * same humans, behind this same yes or no page, then leaves through the same transition. Every other match keeps Skip Map as it was. */
        if (!(Menu_IsQuickmatchMatch() && ScenarioSetup_IsCupSelected() == 0 && Frontend_ShuffleQuickmatch()) &&
            ScenarioSetup_StartRandomCupStage() == 0) {
            Frontend_RequestScreenMode(0);
            SmXlate_SwitchScreen(20);
        } else {
#if __SIZEOF_POINTER__ > 4
            Frontend_StartMenuImageTransition(GUEST_PTR(g_residentChoiceScreen, s32 *));
#else
#line 57
            Frontend_StartMenuImageTransition(GUEST_PTR(g_residentChoiceScreen, void *));
#endif
#line 58
        }
        return 0;
    }
    return 0;
}

/* 8042E080_94.CPP */
#if !(defined(VERSION_US))
/* Dispatches event eventKind through this file's 12-byte handler table, whose rows hold an event at g_residentEventEntries, an actor kind at g_residentActorEventKinds and a handler at g_residentActorEventHandlers: the first row whose event equals eventKind and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*ResidentActorEventHandler)(void *, s32, s32, s32, s32);

extern FieldRow g_residentEventEntries[];
extern FieldRow g_residentActorEventKinds[];
extern ResidentActorEventHandler g_residentActorEventHandlers;

s32 Frontend_DispatchResidentActorEvent(void *menuActor, s32 eventKind, s32 eventDataOne, s32 eventDataTwo, s32 eventDataThree) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_residentActorEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 79
    if (row->handler != 0) {
#endif
#line 80
        do {
            if (row->event == eventKind) {
                actor = menuActor;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(menuActor, eventKind, eventDataOne, eventDataTwo, eventDataThree);
#else
#line 85
                    return row->handler(menuActor, eventKind, eventDataOne, eventDataTwo, eventDataThree);
#endif
#line 86
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 89
        } while (row->handler != 0);
#endif
#line 90
    }
    return 0;
}
#endif

#if defined(VERSION_EU_X)
unsigned int func_804364E4_de_padding_12734C[1] = {
    0x27BDFFE8,
};
#endif

#if defined(VERSION_EU)
unsigned int func_804364E4_de_padding_1AD214[3] = {
    0x000210C0, 0x00521021, 0x00021880,
};
#endif
