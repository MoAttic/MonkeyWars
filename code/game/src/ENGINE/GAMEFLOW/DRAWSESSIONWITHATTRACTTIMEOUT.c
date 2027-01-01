#include "PORT/SCREEN_SWITCH.H"
#include "COMMON/WORLD.H"
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/SHOWCASE.H"
#include "qcommon/com_showcase.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "include_asm.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/ROUND_STATE_VARIANTS.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "ONSCRN/HUD_DRAW.H"
#include "RENDER/TIMED_SESSION_TRANSITIONS.H"
#include "ENGINE/GAMEFLOW/DRAWSESSIONWITHATTRACTTIMEOUT.H"

/* Requests a switch of the session into mode 0x14: when the pending 0x1000 flag is set outside modes 0xB and 0xC and a target is given it records that target with phase 2 and clears the flags; otherwise, once Cinema_IsSequenceIdle accepts the flags, it saves the current mode, enters mode 0x14 with the given argument at phase 1, and sets the timer when Control_IsSnapshotActive_Camera allows. */


extern s32 Cinema_IsSequenceIdle(void);

extern void BeginModeTransition(GameSession *session, s32 targetMode);
#line 19
void HandleSessionTransitionInput(GameSession *session, s32 cancelTarget, s32 target) {
    s32 pending;
    s32 *flags;

    const bool entering = session->mode == 11 || session->mode == 12;
    if (entering && !g_gameSettings.counters.transitionActive) {
        if (G_SequenceEnterTake()) {
            BeginModeTransition(session, target);
            return;
        }
    }
#line 23
    flags = (s32 *)&g_combinedControllerProfile.pressedButtons;
    pending = (s32)((u32)*flags & 0x1000U);
    if ((unsigned)(session->mode - 11) < 2) {
        pending = 0;
    }
    if (pending != 0 && target != -1) {
        session->phase = 2;
        session->target = target;
        *flags = 0;
        return;
    }
    if (Cinema_IsSequenceIdle() != 0) {
        s32 mode = session->mode;

        session->phase = 1;
        session->timer = 0;
        session->mode = 20;
        session->target = cancelTarget;
        session->previousMode = mode;
        if (Control_IsSnapshotActive() != 0) {
            session->timer = (1.0f);
        }
    }
}

/* Calls cleanup functions on a game state and optionally transitions control state when conditions change. */


extern void BeginModeTransition(GameSession *session, s32 targetMode);
extern void DrawSessionFade(struct GameSession *session);
extern void Frontend_EndAttractDemo(void);

/* Steps the world of a match and draws its views on a tick a picture shows. The world is drawn once a picture. */
static void run_world(void) {
    Scene_StepWorld(&g_world);
    if (!Hud_FrameUnseen()) {
        Scene_DrawWorld(&g_world);
    }
    Scene_FinishWorld(&g_world);
}

static void ReturnFromAttract(GameSession *session) {
    Frontend_EndAttractDemo();
    G_SequenceEnd();
    G_ScreenSwitch(2);
    BeginModeTransition(session, 8);
    session->transitionTime = 0;
}


#line 62
void DrawSessionWithAttractTimeout(void *session) {
    GameSession *state;
    f32 value;

    state = session;
    if (g_gameSettings.counters.transitionActive == 1 && G_SequenceTake()) {
        g_gameSettings.counters.transitionActive = 0;
        ReturnFromAttract(state);
    }
#line 67
    if (g_gameSettings.counters.transitionActive == 1) {
        value = state->transitionTime;
        if (g_attractTimeoutBegin < value) {
            if (g_attractTimeoutFinish < value) {
                g_gameSettings.counters.transitionActive = 0;
                Frontend_EndAttractDemo();
                G_BootStart();
#line 72

                G_ScreenSwitch(2);
                Frontend_RequestScreenMode(0);
                BeginModeTransition(state, 1);
                state->transitionTime = 0;
            } else if (g_combinedControllerProfile.buttons != 0) {
                g_gameSettings.counters.transitionActive = 0;
                Frontend_EndAttractDemo();

                G_ScreenSwitch(2);
                BeginModeTransition(state, 8);
                state->transitionTime = 0;
            }
        }
    }
    run_world();
    OnScreen_DrawStatusBars(&state->hud);
    /* Only us-rev1 makes this call: us, eu, eu-x and de go straight on to DrawSessionFade, two
       instructions shorter, as each cartridge's own bytes show. */
#ifdef VERSION_US_REV1
    Tengine_UpdateArtsendTexturePreview();
#endif
    DrawSessionFade(state);
}

#include "COMMON/SESSIONHANDLERROW.H"


void AdvanceGameClock(GameSession *world) {
    f32 t1;
    f32 t2;
    f32 t3;

    if (world->simFrozen == 0) {
        t1 = g_gameSettings.counters.m_GameTimeFifteenth + g_frameElapsedTime;
        g_gameSettings.counters.m_GameTimeFifteenth = t1;
        if (g_gameClockTicksPerSecond <= t1) {
            t2 = g_gameSettings.counters.m_GameTimeSeconds + g_gameClockUnitIncrement;
            g_gameSettings.counters.m_GameTimeFifteenth = t1 - g_gameClockTicksPerSecond;
            g_gameSettings.counters.m_GameTimeSeconds = t2;
            if (g_gameClockSecondsPerMinute <= t2) {
                t3 = g_gameSettings.counters.m_GameTimeMinutes + g_gameClockUnitIncrement;
                g_gameSettings.counters.m_GameTimeSeconds = t2 - g_gameClockSecondsPerMinute;
                g_gameSettings.counters.m_GameTimeMinutes = t3;
                if (g_gameClockSecondsPerMinute <= t3) {
                    g_gameSettings.counters.m_GameTimeMinutes = t3 - g_gameClockSecondsPerMinute;
                    g_gameSettings.counters.m_GameTimeHours = g_gameSettings.counters.m_GameTimeHours + g_gameClockUnitIncrement;
                }
            }
        }
    }
}

#include "COMMON/SESSIONHANDLERROW.H"
extern f32 g_roundTimeoutBegin, g_roundTimeoutFinish;
extern void BeginModeTransition(GameSession *, s32);
extern void DrawSessionFade(GameSession *);

void Session_DrawSessionWithRoundTimeout(GameSession *session) {
    CGameStatus *counters = &g_gameSettings.counters;
    f32 time;
    if (counters->transitionActive == 1 && G_SequenceTake()) {
        counters->transitionActive = 0;
        ReturnFromAttract(session);
    }
#line 153
    if (counters->transitionActive == 1) {
        time = session->transitionTime;
        if (g_roundTimeoutBegin < time) {
            if (Com_ShowcaseDemoEnds(time, g_roundTimeoutFinish, G_OptionInt("g_demoSeconds"),
                                     G_OptionInt("g_viewCycle"), g_gameClockTicksPerSecond)) {
                counters->transitionActive = 0;
                Frontend_EndAttractDemo();
                G_BootStart();
#line 158
                            G_ScreenSwitch(2);
                Frontend_RequestScreenMode(0);
                BeginModeTransition(session, 1);
                session->transitionTime = 0;
            } else if (g_combinedControllerProfile.buttons != 0) {
                counters->transitionActive = 0;
                Frontend_EndAttractDemo();
                            G_ScreenSwitch(2);
                BeginModeTransition(session, 8);
                session->transitionTime = 0;
            }
        }
    }
    run_world();
    OnScreen_DrawStatusBars(&session->hud);
#ifdef VERSION_US_REV1
    Tengine_UpdateArtsendTexturePreview();
#endif
    DrawSessionFade(session);
}
