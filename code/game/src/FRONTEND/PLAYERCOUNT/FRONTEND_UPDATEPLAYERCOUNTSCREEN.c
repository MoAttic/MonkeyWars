#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/INTEGERSTATE530.H"
#include "FRONTEND/FRONTEND_DISPATCHPLAYERCOUNTEVENT.H"
#include "RENDER/SOUNDELEMENT_PLAYFLATSOUND.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playerCountScreen;
#else
#line 13
extern GUEST_PTR_FIELD(void *) g_playerCountScreen;
#define g_playerCountScreen STORAGE_VIEW(g_playerCountScreen, SettingsScreenState *)
#endif
extern void SmpSlider_SetTransitionMode(void *, s32);

/* Releases the object g_playerCountScreen holds through Cache_FreeMemory, clears g_playerCountScreen and returns zero. */



/* Runs the screen g_playerCountScreen each frame: past stage 1 of g_selectionMessageStage it only calls Tsmos_DeactivateControllerState;
   otherwise it calls Tsmos_ActivateControllerState and, while its menu reports 3, counts the delay at 0xC down and
   on expiry scrolls the list at 0x8 back one row, wrapping to the menu's own row count, and
   restarts the delay at 3; when the menu reports 4 it calls MarkMenuEventHandled and leaves through
   SmXlate_SwitchScreen with the stored target or Menu_ReturnToPreviousScreen when that is -1. Returns zero. Written
   from the assembly as a switch on the menu result, matching on the first trial. */








extern void Tsmos_DeactivateControllerState(void);

extern void Tsmos_ActivateControllerState(void);

extern s32 SmpSlider_GetTransitionMode(struct MenuFrontendUpdatePlayModeMenu *);

extern void MarkMenuEventHandled(void);

extern void SmXlate_SwitchScreen(s32);


/* Activates the requested player slots and creates any missing players when entering the screen. */







extern unsigned char g_playerSettings[];
#define g_playerSettings STORAGE_VIEW(g_playerSettings, PlayerCountSettingsSlotView [])

extern s8 g_profileSlotIndices[];

extern void MarkMenuEventHandled(void);

/* Calls MarkMenuEventHandled, then sets the word at offset 0x10 of the object g_playerCountScreen points to to -1 and
   calls SmpSlider_SetTransitionMode on the object's first word with 2, returning zero. */




/* When the fourth argument is one, calls MarkMenuEventHandled, advances the word at 0x20 of the object g_playerCountScreen holds while Control_IsControllerConnected reports one for it and it is below Control_CountConnectedControllers_FrontendUpdateplayercountscreen's limit, formats that word into the object's text at 0x14 through XStdio_FormatBuffer with s_playerCountFormat, and plays sound 0xE81 through SoundElement_PlayFlatSound; returns zero.
   Adapted from Menu_StartOptionsImageTransition with the object chain changed to a guarded counter increment, text format and sound call. */








extern int XStdio_FormatBuffer(void *, const char *, ...);


/* Slider-down handler: when the fourth argument is one, calls MarkMenuEventHandled, lowers the value at
   offset 0x20 of the object g_playerCountScreen points to by one while it is at least 2, formats it into the
   text at offset 0x14 with s_playerCountFormat through XStdio_FormatBuffer and plays sound 0xE81. Returns zero. */




/* Dispatches event eventId through this file's 12-byte handler table, whose rows hold an event at g_playerCountEventIds, an actor kind at g_playerCountEventActorKinds and a handler at g_playerCountEventHandlers: the first row whose event equals eventId and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*PlayerCountEventHandler)(void *, s32, s32, s32, s32);



extern PlayerCountEventHandler g_playerCountEventHandlers;

s32 Frontend_DestroyPlayerCountScreen(void) {
#if __SIZEOF_POINTER__ > 4
    Cache_FreeMemory(GUEST_GET(g_playerCountScreen, SettingsScreenState *));
#else
#line 94
    Cache_FreeMemory(g_playerCountScreen);
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_playerCountScreen, 0);
#else
#line 95
    g_playerCountScreen = 0;
#endif
    return 0;
}

s32 Frontend_UpdatePlayerCountScreen(void) {
    s32 result;

    if (g_selectionMessageStage >= 2) {
        Tsmos_DeactivateControllerState();
        return 0;
    }
    Tsmos_ActivateControllerState();
#if __SIZEOF_POINTER__ > 4
    switch (result = SmpSlider_GetTransitionMode(GUEST_GET(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.menu, struct MenuFrontendUpdatePlayModeMenu *))) {
#else
#line 107
    switch (result = SmpSlider_GetTransitionMode(g_playerCountScreen->head.menu)) {
#endif
#line 108
    case 3:
#if __SIZEOF_POINTER__ > 4
        if (--GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.delay <= 0) {
#else
#line 109
        if (--g_playerCountScreen->head.delay <= 0) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.list, struct ChoiceMenuCellView *)->transitionTimer--;
#else
#line 110
            g_playerCountScreen->head.list->transitionTimer--;
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.list, struct ChoiceMenuCellView *)->transitionTimer + GUEST_GET(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.list, struct ChoiceMenuCellView *)->transitionDuration < 0) {
#else
#line 111
            if (g_playerCountScreen->head.list->transitionTimer + g_playerCountScreen->head.list->transitionDuration < 0) {
#endif
#line 112
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.list, struct ChoiceMenuCellView *)->transitionTimer = GUEST_GET(GUEST_GET(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.menu, struct MenuFrontendUpdatePlayModeMenu *)->list, struct ChoiceMenuCellView *)->transitionDuration;
#else
#line 112
                g_playerCountScreen->head.list->transitionTimer = g_playerCountScreen->head.menu->list->transitionDuration;
#endif
#line 113
            }
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.delay = result;
#else
#line 114
            g_playerCountScreen->head.delay = result;
#endif
        }
        break;
    case 4:
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.target != -1) {
#else
#line 119
        if (g_playerCountScreen->head.target != -1) {
#endif
#if __SIZEOF_POINTER__ > 4
            SmXlate_SwitchScreen(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.target);
#else
#line 120
            SmXlate_SwitchScreen(g_playerCountScreen->head.target);
#endif
            return 0;
        }
        Menu_ReturnToPreviousScreen();
        break;
    default:
        return 0;
    }
    return 0;
}

int Frontend_ConfirmPlayerCount(void) {
    int i;
    PlayerCountSettingsSlotView *slot;

    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.target = 7;
#else
#line 136
    g_playerCountScreen->head.target = 7;
#endif
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetTransitionMode(GUEST_GET(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->head.menu, void *), 2);
#else
#line 137
    SmpSlider_SetTransitionMode(g_playerCountScreen->head.menu, 2);
#endif
#line 138
#if __SIZEOF_POINTER__ > 4
    for (i = 0; i < GUEST_GET(g_playerCountScreen, SettingsScreenState *)->count; i++) {
#else
#line 138
    for (i = 0; i < g_playerCountScreen->count; i++) {
#endif
        slot = &g_playerSettings[i];
        slot->active = 1;
        slot->index = i;
        if (g_profileSlotIndices[i * 400] < 0) {
            Player_InitializeProfileSlot(i);
        }
    }
    return 0;
}

s32 Frontend_CancelPlayerCount(void) {
    SettingsScreenState *state;

    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_playerCountScreen, SettingsScreenState *);
#else
#line 153
    state = g_playerCountScreen;
#endif
    state->head.target = -1;
#if __SIZEOF_POINTER__ > 4
    SmpSlider_SetTransitionMode(GUEST_GET(state->head.menu, void *), 2);
#else
#line 155
    SmpSlider_SetTransitionMode(state->head.menu, 2);
#endif
#line 156
    return 0;
}

s32 Frontend_IncreasePlayerCount(void *a0, void *a1, void *a2, s32 press) {
    SettingsScreenState *object;

    if (press != 1) {
        return 0;
    }
    MarkMenuEventHandled();
#if RAGE_NATIVE_SETTINGS
    {
        s32 limit = Control_CountConnectedControllers();
#if __SIZEOF_POINTER__ > 4
        object = GUEST_GET(g_playerCountScreen, SettingsScreenState *);
#else
        object = g_playerCountScreen;
#endif
        if (object->count < limit && Control_IsControllerConnected(object->count) == press) {
            object->count++;
        } else if (object->count > 1) {
            object->count = 1;
        }
    }
#else
#if __SIZEOF_POINTER__ > 4
    if (Control_IsControllerConnected(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->count) == press) {
#else
#line 166
    if (Control_IsControllerConnected(g_playerCountScreen->count) == press) {
#endif
#if __SIZEOF_POINTER__ > 4
        object = GUEST_GET(g_playerCountScreen, SettingsScreenState *);
#else
#line 167
        object = g_playerCountScreen;
#endif
        if (object->count < Control_CountConnectedControllers()) {
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_playerCountScreen, SettingsScreenState *)->count++;
#else
#line 169
            g_playerCountScreen->count++;
#endif
        }
    }
#endif
#if __SIZEOF_POINTER__ > 4
    XStdio_FormatBuffer(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->text, s_playerCountFormat, GUEST_GET(g_playerCountScreen, SettingsScreenState *)->count);
#else
#line 172
    XStdio_FormatBuffer(g_playerCountScreen->text, s_playerCountFormat, g_playerCountScreen->count);
#endif
    SoundElement_PlayFlatSound(3713);
    return 0;
}

s32 Frontend_DecreasePlayerCount(void *first, void *second, void *third, s32 fourth) {
    s32 value;

    if (fourth != 1) {
        return 0;
    }
    MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
    value = GUEST_GET(g_playerCountScreen, SettingsScreenState *)->count;
#else
#line 184
    value = g_playerCountScreen->count;
#endif
    if (value >= 2) {
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(g_playerCountScreen, SettingsScreenState *)->count = value - 1;
#else
#line 186
        g_playerCountScreen->count = value - 1;
#endif
    }
#if __SIZEOF_POINTER__ > 4
    XStdio_FormatBuffer(GUEST_GET(g_playerCountScreen, SettingsScreenState *)->text, s_playerCountFormat, GUEST_GET(g_playerCountScreen, SettingsScreenState *)->count);
#else
#line 188
    XStdio_FormatBuffer(g_playerCountScreen->text, s_playerCountFormat, g_playerCountScreen->count);
#endif
    SoundElement_PlayFlatSound(3713);
    return 0;
}

s32 Frontend_DispatchPlayerCountEvent(void *widget, s32 eventId, s32 eventData0, s32 eventData1, s32 eventData2) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_playerCountEventTable;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 198
    if (row->handler != 0) {
#endif
#line 199
        do {
            if (row->event == eventId) {
                actor = widget;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, MenuElementHandler)(widget, eventId, eventData0, eventData1, eventData2);
#else
#line 204
                    return row->handler(widget, eventId, eventData0, eventData1, eventData2);
#endif
#line 205
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 208
        } while (row->handler != 0);
#endif
#line 209
    }
    return 0;
}
