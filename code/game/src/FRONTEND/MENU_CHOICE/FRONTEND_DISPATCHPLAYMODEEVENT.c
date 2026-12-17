#include "PORT/STORAGE_VIEW.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/FRONTEND_DISPATCHPLAYMODEEVENT.H"

/* On event 3 with value 0xA, calls MarkMenuEventHandled, sets the word at offset 0x18 of the object
   g_playModeMenuState points to to 0x1C and calls SmpSlider_SetTransitionMode on its first word with 2. Returns zero. */


#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_playModeMenuState;
#else
#line 13
extern GUEST_PTR_FIELD(void *) g_playModeMenuState;
#define g_playModeMenuState STORAGE_VIEW(g_playModeMenuState, struct StateFrontendHandlePlayModeShortcut *)
#endif

extern void MarkMenuEventHandled(void);

extern void SmpSlider_SetTransitionMode(void *, s32);

/* Dispatches event event through this file's 12-byte handler table, whose rows hold an event at g_playModeEventIds, an actor kind at g_playModeEventKinds and a handler at g_playModeEventHandlers: the first row whose event equals event and whose kind equals the actor's halfword kind at 0xC, or is the wildcard 0x7530, receives all five arguments and its result is returned; with no such row, or an empty table, the result is zero. Adapted from N64Eng_DispatchNumericWidgetEvent. */

typedef s32 (*PlayModeEventHandler)(void *, s32, s32, s32, s32);

extern PlayModeEventHandler g_playModeEventHandlers;
#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_OPTIONS.H"
#endif

s32 Frontend_HandlePlayModeShortcut(void *first, void *second, u32 event, s32 value) {
    struct StateFrontendHandlePlayModeShortcut *state;

#if RAGE_NATIVE_SETTINGS
    if (Frontend_MainMenuWhooshActive()) {
        return 0;
    }
#endif
    if ((event >> 16) == 3 && value == 10) {
        MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
        state = GUEST_GET(g_playModeMenuState, struct StateFrontendHandlePlayModeShortcut *);
#else
#line 30
        state = g_playModeMenuState;
#endif
        state->value = 28;
#if __SIZEOF_POINTER__ > 4
        SmpSlider_SetTransitionMode(GUEST_GET(state->first, void *), 2);
#else
#line 32
        SmpSlider_SetTransitionMode(state->first, 2);
#endif
#line 33
    }
    return 0;
}

#if RAGE_NATIVE_SETTINGS
#include "COMMON/GAME_SESSION.H"
#include "FRONTEND/MENUIMAGE.H"
#include "PORT/MENU_WHOOSH_SOUND.H"
extern s32 SmpSlider_GetTransitionMode(void *);
extern void Tsmos_DeactivateControllerState(void);
extern void SmXlate_SwitchScreen(s32);
extern void SetN64_BeginModeTransition(GameSession *, s32);
extern void Frontend_InitMenuImage(s32 *, s32, s32, s32, s32);
extern void Frontend_StartMenuImageTransition(s32 *);
extern void Frontend_DrawMenuImage(void *);
extern void Frontend_AdvanceMenuImageTransition(s32 *);
extern s32 Frontend_GetMenuImageState(s32 *);

/* Host-side menu image whoosh state for Main Menu (Screen 3) Quit Game and Back-to-Title exits. Kept in host static
 * storage so 32-bit and 64-bit guest RDRAM layouts stay identical.
 *
 * The whoosh is one game tick per image frame, whatever the picture rate: the frame step (Frontend_UpdateMainMenuWhoosh)
 * owns the frame counter and the draw step only shows the current frame. The step advances a frame only after the draw
 * step has shown it, so a tick that draws twice never skips a frame and a tick that draws nothing never cuts one.
 *   SWEEP   frames 0 to 12 of image 103 sweep across the Main Menu.
 *   HOLD    the solid frame 12 holds while the exit waits: Back retries the Title fade each tick until it starts, Quit
 *           waits for the end event of sound 3715 so closing the game does not cut it.
 *   EXITED  the exit ran; frame 12 holds until the screen is destroyed.
 *
 * The sweep asks the sound element context for the end of sound 3715 as it starts it (SoundElement_WatchSoundEnd). The
 * audio frame posts the end once no voice still sounds it (Frontend_OnSoundEnded), from the audio thread, so the flag
 * that holds it is volatile. */
enum { MAIN_MENU_WHOOSH_IMAGE = 103, MAIN_MENU_WHOOSH_HOLD_FRAME = 12, MAIN_MENU_DRAW_EVENT = 0xE0A };
enum { MAIN_MENU_WHOOSH_IDLE, MAIN_MENU_WHOOSH_SWEEP, MAIN_MENU_WHOOSH_HOLD, MAIN_MENU_WHOOSH_EXITED };
static MenuImageState s_mainMenuWhoosh;
static s32 s_mainMenuWhooshTarget;
static s32 s_mainMenuWhooshPhase;
static s32 s_mainMenuWhooshShown;
static volatile s32 s_mainMenuWhooshSounding;

s32 Frontend_MainMenuWhooshActive(void) {
    return s_mainMenuWhooshTarget != 0;
}

void Frontend_ResetMainMenuWhoosh(void) {
    s_mainMenuWhooshTarget = 0;
    s_mainMenuWhooshPhase = MAIN_MENU_WHOOSH_IDLE;
    s_mainMenuWhooshShown = 0;
    s_mainMenuWhooshSounding = 0;
}

void Frontend_OnSoundEnded(s32 sound) {
    if (sound == SOUND_MENU_WHOOSH) {
        s_mainMenuWhooshSounding = 0;
    }
}

static s32 start_main_menu_whoosh(s32 target) {
    struct StateFrontendHandlePlayModeShortcut *state;
    void *fade;
    s32 mode;

    if (s_mainMenuWhooshTarget != 0) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    state = GUEST_GET(g_playModeMenuState, struct StateFrontendHandlePlayModeShortcut *);
    fade = state != 0 ? GUEST_GET(state->first, void *) : 0;
#else
    state = g_playModeMenuState;
    fade = state != 0 ? state->first : 0;
#endif
    if (fade != 0) {
        mode = SmpSlider_GetTransitionMode(fade);
        if (mode == 2 || mode == 4) {
            return 0;
        }
    }
    Frontend_ResetMainMenuWhoosh();
    s_mainMenuWhooshTarget = target;
    s_mainMenuWhooshPhase = MAIN_MENU_WHOOSH_SWEEP;
    Tsmos_DeactivateControllerState();
    Frontend_InitMenuImage((s32 *)&s_mainMenuWhoosh, MAIN_MENU_WHOOSH_IMAGE, 0, 0, 0);
    Frontend_StartMenuImageTransition((s32 *)&s_mainMenuWhoosh);
    s_mainMenuWhooshSounding = 1;
    SoundElement_WatchSoundEnd(SOUND_MENU_WHOOSH);
    return 1;
}

/* Escape, B and gamepad Back on the Main Menu (event 2): sweep the Main Menu away with the canonical menu image whoosh,
 * then enter mode 20 targeting the Title (mode 8) so the standard Title fade-in runs without fading to black first. */
s32 Frontend_RequestMainMenuBack(void) {
    return start_main_menu_whoosh(MAIN_MENU_TITLE_TARGET);
}

/* QUIT GAME on the Main Menu: sweep the Main Menu away with the canonical menu image whoosh before requesting host
 * shutdown so the animation and sound complete cleanly. */
s32 Frontend_RequestMainMenuQuit(void) {
    return start_main_menu_whoosh(MAIN_MENU_QUIT_TARGET);
}

/* Switch to Screen 2 and enter mode 20 aimed at the Title (mode 8) with phase 1 (timer 0.0f), matching the cartridge's
 * standard return-to-Title fade-in with no preceding fade-to-black. Returns 1 when the transition started. */
s32 Frontend_BeginMainMenuTitleFade(void) {
    enum { BLANK_SCREEN = 2, TITLE_MODE = 8, TRANSITION_MODE = 20 };

    if (g_gameSession.phase == 2 || g_gameSession.mode == TRANSITION_MODE) {
        return 0;
    }
    SmXlate_SwitchScreen(BLANK_SCREEN);
    SetN64_BeginModeTransition(&g_gameSession, TITLE_MODE);
    g_gameSession.transitionTime = 0;
    return 1;
}

/* Post-widget draw pass (event 0xE0A, itemId 1) for Screen 3: shows the current whoosh frame over Main Menu, then the
 * solid frame 12 while the exit waits and after it ran. Drawing never moves the sweep. */
s32 Frontend_DrawMainMenuWhoosh(void) {
    MenuImageState hold;

    if (s_mainMenuWhooshPhase == MAIN_MENU_WHOOSH_IDLE) {
        return 0;
    }
    if (s_mainMenuWhooshPhase == MAIN_MENU_WHOOSH_SWEEP) {
        Frontend_DrawMenuImage(&s_mainMenuWhoosh);
        s_mainMenuWhooshShown = 1;
        return 1;
    }
    hold = s_mainMenuWhoosh;
    hold.frame = MAIN_MENU_WHOOSH_HOLD_FRAME;
    hold.state = 1;
    Frontend_DrawMenuImage(&hold);
    return 1;
}

/* Runs the exit the whoosh was started for once the sweep is done. Returns 1 when it ran, 0 to try again next tick.
 * The phase turns EXITED before the exit runs: the Title fade switches screens, and the Main Menu's destroy resets the
 * whoosh to IDLE, which must stand. */
static s32 run_main_menu_whoosh_exit(void) {
    if (s_mainMenuWhooshTarget == MAIN_MENU_QUIT_TARGET) {
        if (s_mainMenuWhooshSounding) {
            return 0;
        }
        s_mainMenuWhooshPhase = MAIN_MENU_WHOOSH_EXITED;
        MarkMenuEventHandled();
        NativeOptions_QuitGame();
        return 1;
    }
    s_mainMenuWhooshPhase = MAIN_MENU_WHOOSH_EXITED;
    if (!Frontend_BeginMainMenuTitleFade()) {
        /* A fade or mode change already in flight refused it before switching anything: hold and retry. */
        s_mainMenuWhooshPhase = MAIN_MENU_WHOOSH_HOLD;
        return 0;
    }
    MarkMenuEventHandled();
    return 1;
}

/* Frame step for Screen 3, once a game tick: keeps controller input off while the whoosh runs, moves the sweep one frame
 * once the draw step has shown the current one, and runs Quit Game or the standard Title fade-in after all 13 frames
 * have been shown. */
s32 Frontend_UpdateMainMenuWhoosh(void) {
    if (s_mainMenuWhooshPhase == MAIN_MENU_WHOOSH_IDLE) {
        return 0;
    }
    Tsmos_DeactivateControllerState();
    if (s_mainMenuWhooshPhase == MAIN_MENU_WHOOSH_SWEEP) {
        if (!s_mainMenuWhooshShown) {
            return 1;
        }
        s_mainMenuWhooshShown = 0;
        Frontend_AdvanceMenuImageTransition((s32 *)&s_mainMenuWhoosh);
        if (Frontend_GetMenuImageState((s32 *)&s_mainMenuWhoosh) != 2) {
            return 1;
        }
        s_mainMenuWhooshPhase = MAIN_MENU_WHOOSH_HOLD;
    }
    if (s_mainMenuWhooshPhase == MAIN_MENU_WHOOSH_HOLD) {
        run_main_menu_whoosh_exit();
    }
    return 1;
}
#endif

s32 Frontend_ConsumePlayModeEvent(void) {
    MarkMenuEventHandled();
#if RAGE_NATIVE_SETTINGS
    Frontend_RequestMainMenuBack();
#endif
    return 0;
}

s32 Frontend_DispatchPlayModeEvent(void *eventTarget, s32 event, s32 itemId, s32 value, s32 context) {
    s32 actor_kind;
    MenuActorInputView *actor;
    const ResidentEventHandlerEntry *row = g_playModeEventTable;

#if RAGE_NATIVE_SETTINGS
    if (event == MAIN_MENU_DRAW_EVENT && itemId == 1 && eventTarget != 0 &&
        ((MenuActorInputView *)eventTarget)->input == 3 &&
        Frontend_DrawMainMenuWhoosh()) {
        return 0;
    }
#endif

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(row->handler)!= 0) {
#else
#line 47
    if (row->handler != 0) {
#endif
#line 48
        do {
            if (row->event == event) {
                actor = eventTarget;
                actor_kind = actor->input;
                if ((row->actorKind == actor_kind) || (row->actorKind == RESIDENT_EVENT_ANY_ACTOR)) {
#if __SIZEOF_POINTER__ > 4
                    return GUEST_GET_CB(row->handler, ResidentEventHandler)(eventTarget, event, itemId, value, context);
#else
#line 53
                    return row->handler(eventTarget, event, itemId, value, context);
#endif
#line 54
                }
            }
            row++;
#if __SIZEOF_POINTER__ > 4
        } while (GUEST_GET_WORD(row->handler)!= 0);
#else
#line 57
        } while (row->handler != 0);
#endif
#line 58
    }
    return 0;
}
