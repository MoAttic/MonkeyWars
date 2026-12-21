/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The screen 19 events of the Controller Pak: the hooks the resident event table calls, now over the
 * UI_Scene pages. The game opens the pages, feeds them the keyboard name keys each frame and leaves through the same
 * continuation as the cartridge when the slot page is closed.
 */
#include <stdio.h>

#include "COMMON/ENTRYRECAT6C.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCREEN.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/FRONTEND_DISPATCHPAKPROFILEEVENT.H"
#include "TYPES.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/name_entry.h"
#include "ui/screens/pak_pages.h"
#include "ui/ui_screen.h"

extern void Tsmos_DeactivateControllerState(void);
extern void Tsmos_ActivateControllerState(void);
extern void Tsmos_SetTimerState(s32);
extern void Frontend_RequestScreenMode(s32);
extern void Frontend_ContinueCupOrOpenResults(void);
extern void Frontend_OpenControllerModeResults(void);
extern void Achieve_SelectPostResultScreen(void);

enum { CUE_PAK_WHOOSH = 3704 };

/**
 * Plays one flat menu cue.
 * @param cue The cue number.
 */
static void play_cue(uint32_t cue)
{
    const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};
    S_EventPlay(cue, &source, nullptr);
}

/**
 * Opens the Controller Pak pages at the slot list.
 * @param screen Unused, the pages are a UI_Scene and own no widget tree.
 * @return Zero, or the error of the screen registry.
 */
s32 Frontend_CreatePakProfileScreen(void *screen)
{
    (void)screen;
    Pak_Begin();
    const int status = UI_ScreenOpen(PAK_OWNER_PAGES);
    if (status < 0) {
        fprintf(stderr, "Controller Pak pages did not open: %s\n", motech_status_name(status));
        return status;
    }
    Frontend_RequestScreenMode(0);
    Tsmos_DeactivateControllerState();
    Tsmos_SetTimerState(0);
    play_cue(CUE_PAK_WHOOSH);
    return 0;
}

/**
 * Closes both Controller Pak screens and gives the controller back to the game.
 * @return Zero.
 */
s32 Frontend_DestroyPakProfileScreen(void)
{
    if (UI_ScreenTop(UI_LAYER_NOTICE) == PAK_OWNER_DIALOG)
        UI_ScreenClose(PAK_OWNER_DIALOG);
    if (UI_ScreenTop(UI_LAYER_MENU) == PAK_OWNER_PAGES)
        UI_ScreenClose(PAK_OWNER_PAGES);
    name_entry_reset();
    Tsmos_ActivateControllerState();
    Tsmos_SetTimerState(1);
    return 0;
}

/**
 * Hands the keyboard keys of the name page to the model once a frame.
 * @param unused0 Unused.
 * @param unused1 Unused.
 * @param event The event number.
 * @return Zero.
 */
s32 Frontend_UpdatePakScreenPanels(s32 unused0, s32 unused1, s32 event)
{
    (void)unused0;
    (void)unused1;
    (void)event;
    Pak_Keys();
    return 0;
}

/**
 * Leaves the pages through the cartridge's continuation once the slot page was closed.
 * @param unused0 Unused.
 * @param unused1 Unused.
 * @param event The event number, one for the frame update.
 * @return Zero.
 */
s32 Frontend_UpdatePakScreenExit(void *unused0, void *unused1, s32 event)
{
    (void)unused0;
    (void)unused1;
    if (event != 1 || !Pak_State()->finished)
        return 0;
    Pak_State()->finished = false;
    play_cue(CUE_PAK_WHOOSH);
    MarkMenuEventHandled();
    switch (g_gameSettings.controllerMode) {
    case 0:
        Frontend_ContinueCupOrOpenResults();
        break;
    case 2:
        Frontend_OpenControllerModeResults();
        break;
    case 1:
    case 3:
    case 4:
        Achieve_SelectPostResultScreen();
        break;
    default:
        break;
    }
    return 0;
}

/**
 * The pad and pointer reach the pages through UI_ScreenInput, so the resident input event has nothing left to do.
 * @param a Unused.
 * @param b Unused.
 * @param event The packed event.
 * @param key The key.
 * @return Zero.
 */
s32 Frontend_HandlePakProfileInput(s32 a, s32 b, u32 event, s32 key)
{
    (void)a;
    (void)b;
    (void)event;
    (void)key;
    return 0;
}

/**
 * The resident table's event 3591 for screen 19.
 * @return Zero.
 */
s32 Frontend_ReturnProfileEventZero(void)
{
    return 0;
}

/**
 * The resident table's name repeat event, now owned by name_entry.
 * @param unused0 Unused.
 * @param unused1 Unused.
 * @param message Unused.
 * @param arg Unused.
 * @return Zero.
 */
int Frontend_ResetNameRepeatOnEvent(int unused0, int unused1, unsigned int message, int arg)
{
    (void)unused0;
    (void)unused1;
    (void)message;
    (void)arg;
    return 0;
}

/**
 * Dispatches one event through the resident table of screen 19.
 * @param eventTarget The actor of the event.
 * @param event The event number.
 * @param eventValue Event value.
 * @param eventData Event data.
 * @param eventContext Event context.
 * @return What the handler returns, zero for an event the table does not list.
 */
#if !defined(VERSION_US)
s32 Frontend_DispatchPakProfileEvent(void *eventTarget, s32 event, s32 eventValue, s32 eventData, s32 eventContext)
{
    const ResidentEventHandlerEntry *row = g_pakProfileHandlersTable;
    for (; row->handler != nullptr; ++row)
        if (row->event == event &&
            (row->actorKind == RESIDENT_EVENT_ANY_ACTOR || row->actorKind == ((MenuActorInputView *)eventTarget)->input))
            return ((ResidentEventHandler)(row->handler))(eventTarget, event, eventValue, eventData, eventContext);
    return 0;
}
#endif
