#include "COMMON/INTEGERSTATE530.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RECORD.H"
#include "COMMON/STATEPAIR.H"
#include "RESMGR/STATEPAIR.H"
#include "COMMON/SLOTRECATCV1.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "FRONTEND/NODE_GETIMAGETEXTURE.H"
#include "FRONTEND/RANDOM_SETUPRANDOMTEAMS.H"
#include "RESMGR/TSMOS_UPDATEFRONTEND.H"
#include "RESMGR/TSMOS_SETIDLETIMER.H"
#include "RESMGR/TSMOS_SHUTDOWNFRONTEND.H"
#include "MATH/N64_ENG.H"
#include "RESMGR/FRAME_HEAP_MARKS.H"
#include "MATH/MENU.H"
#if RAGE_NATIVE_SETTINGS
#include "PORT/NATIVE_HARNESS.H"
#endif

extern s32 g_frontendShutdownState;
extern s8 g_controllerPakFrontendState;
void Tsmos_UpdateFrontend(void) {
    s32 mode;
    s32 value;
    s32 active;
    s32 state;
    if (g_frontendActiveState == 1) {
        ESmem_SwapFrameHeap();
        mode = GetMenuScreenOwner();
        Menu_RouteElementEvent(mode, 3592, 0, 0, 0);
        Menu_DrawScreenStack();
        Node_EvictExpiredImages();
        N64Eng_AdvanceFrameCounter();
        mode = GetMenuScreenOwner();
        active = 1;
        value = 0;
        if (mode == 3) {
            goto mode_three;
        }
        if (mode != 24) {
            goto mode_inactive;
        }
        value = 20;
        goto mode_done;
mode_three:
        value = 300;
        goto mode_done;
mode_inactive:
        active = 0;
mode_done:
#if RAGE_NATIVE_SETTINGS
        /* A test harness's match starts where the idle demo starts, without the idle wait. */
        if ((g_gameSettings.counters.transitionActive == 0) && (active == 1) && Frontend_RunHarnessRequest(mode)) {
            Tsmos_SetIdleTimer(0.0f);
        }
#endif
        if ((g_gameSettings.counters.transitionActive == 0) && (active == 1) && ((f32)(value * 15) < g_frontendTimerState.value)) {
            Random_SetupRandomTeams();
            Stage_StartConfiguredMatch();
            Tsmos_SetIdleTimer(0.0f);
        }
        g_frontendTimerState.value += g_frameElapsedTime;
        state = g_frontendTimerState.state;
        if (state == 1) {
            g_frontendTransitionCountdown--;
            if (g_frontendTransitionCountdown <= 0) {
                g_frontendTransitionCountdown = 60;
#ifdef RAGE_NATIVE_SETTINGS
                /* State 1 makes the next controller poll take the reply of the exchange it left running as a status
                 * query. Only state 0 has one running: a pak access sets state 2 after it took that reply, and the
                 * poll would then wait for a reply that never comes. The request comes again 60 frames later. */
                if (g_controllerPakFrontendState == 0) {
                    g_controllerPakFrontendState = state;
                }
#else
                g_controllerPakFrontendState = state;
#endif
            }
        }
        if (g_frontendShutdownState == 1) {
            Tsmos_ShutdownFrontend();
        }
    }
}
#if defined(VERSION_EU)
void Tsmos_InitializeEuropeanFrontend(void);
#else
void InitFrontendMenus(void);
#endif
void Join_ResetJoinRequestEntries(void);
void Tsmos_InitFrontendOnce(void) {
    if (g_frontendActiveState == 0) {
        Join_ResetJoinRequestEntries();
#if defined(VERSION_EU)
        Tsmos_InitializeEuropeanFrontend();
#else
        InitFrontendMenus();
#endif
    }
}
