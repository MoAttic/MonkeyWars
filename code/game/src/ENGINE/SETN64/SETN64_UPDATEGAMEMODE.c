#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/SESSION_HANDLER_AND_RENDER_STATE.H"
#include "RENDER/RECORD_OUTPUT_AND_TIMED_SESSION_VIEWS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TRIPLE.H"
#if RAGE_NATIVE_SETTINGS
#include "renderer/r_interp.h"
#endif
extern f32 g_snapshotModeTransitionTimer;

void SetN64_BeginModeTransition(GameSession *session, s32 targetMode) {
    s32 saved;

    saved = session->mode;
    session->phase = 1;
    session->timer = 0;
    session->mode = 20;
    session->target = targetMode;
    session->previousMode = saved;
    if (Control_IsSnapshotActive() != 0) {
        session->timer = g_snapshotModeTransitionTimer;
    }
#if RAGE_NATIVE_SETTINGS
    R_InterpGlobalReset();
#endif
}

/** Set the state byte and linked value in a large object. */
void SetN64_SetTransitionTarget(GameSession *object, int value) {
    object->phase = 2;
    object->target = value;
}

typedef void (*SessionUpdateHandler)(void *);


extern void SetN64_UpdateFrameTiming(void *world);

#if RAGE_NATIVE_SETTINGS
#include "CAMERA/CCINEMA_UPDATESEQUENCE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
extern s32 Cinema_IsSequenceIdle(void);
extern s32 Cinema_IsSequenceActive(void);
extern void Cinema_RequestSequenceFade(void);
#include "PORT/BOOT_MODES.H"
extern int n64c_menu_boot_skip(void);
extern int n64c_menu_sequence_pending(void);
extern void n64c_menu_sequence_begin(void); extern void n64c_menu_sequence_end(void);
extern void Control_DisableAllControllerPaks(void);
extern void SetN64_ResetMode4Effects(void);
extern void SmXlate_SwitchScreen(s32 index);
extern void NativeOptions_BootGameSettings(void);

static int SetN64_SkipBootSequence(GameSession *session) {
    if (g_attractTimeoutEnabled || g_gameSettings.counters.transitionActive ||
        (!Boot_ModeIsIntro(session->mode) && session->mode != BOOT_MODE_TRANSITION))
        return 0;
    const int skip_intro = n64c_menu_boot_skip();
    if (!skip_intro && !n64c_menu_sequence_pending()) return 0;
    /* The skipped intro ran the init of mode 4, the last one before the title, and that init clears the texture
       effect the data section starts with (every CI palette drawn through the monochrome recolour). The skip runs
       the same init, so the title never draws in green noise. */
    SetN64_ResetMode4Effects();
    if (session->mode == BOOT_MODE_TRANSITION) {
        if (skip_intro && session->target == BOOT_MODE_PAK_PROBE) {
            Control_DisableAllControllerPaks();
            session->target = BOOT_MODE_TITLE;
        } else if (session->target > BOOT_MODE_PAK_PROBE && Boot_ModeIsIntro(session->target)) {
            session->target = BOOT_MODE_TITLE;
        }
    } else if (session->mode != BOOT_MODE_TITLE) {
        if (session->mode == BOOT_MODE_PAK_PROBE && session->target != BOOT_MODE_TITLE) {
            SmXlate_SwitchScreen(2);
            Control_DisableAllControllerPaks();
        }
        SetN64_SetTransitionTarget(session, BOOT_MODE_TITLE);
        return 1;
    }
    return 0;
}

static void SetN64_UpdateArenaSequence(s32 mode) {
    /* The scene can still be playing its opening track after it enters gameplay mode. */
    if (mode == 13) {
        if (!Cinema_IsSequenceIdle()) {
            if (!n64c_menu_sequence_pending()) return;
            CCinema_ProcessPendingTrack();
            if (!Cinema_IsSequenceActive()) return;
            Cinema_RequestSequenceFade();
        } else if (g_world.frozen != 0) {
            /* The pending level load has not had a chance to request the track. */
            return;
        }
    }
    n64c_menu_sequence_end();
}
#endif




#line 44
void SetN64_UpdateGameMode(void *session) {
    s32 field;
    SessionUpdateHandler fn;

    if (g_sessionUpdateResetFlag != 0) {
        g_sessionUpdateResetFlag = 0;
    }
    Control_TickSnapshotCountdown();
    field = ((GameSession *)session)->mode;
#if __SIZEOF_POINTER__ > 4
    fn = GUEST_GET_CB(((SessionHandlerRow *)g_sessionUpdateHandlers)[field].update, SessionUpdateHandler);
#else
#line 53
    fn = ((SessionHandlerRow *)g_sessionUpdateHandlers)[field].update;
#endif
#line 54
#if RAGE_NATIVE_SETTINGS
    NativeOptions_BootGameSettings();
    if (SetN64_SkipBootSequence(session)) {
        fn = 0;
    } else {
        extern void SetN64_AdvanceBootOnPress(GameSession *);
        s32 phase_before = ((GameSession *)session)->phase;
        SetN64_AdvanceBootOnPress(session);
        if (phase_before != 2 && ((GameSession *)session)->phase == 2) fn = 0;
    }
#endif
#line 54
    if (fn != 0) {
        fn(session);
        field = ((GameSession *)session)->mode;
    }
#if RAGE_NATIVE_SETTINGS
    if (field >= 13 && field < 20 && !g_attractTimeoutEnabled && !g_gameSettings.counters.transitionActive)
        SetN64_UpdateArenaSequence(field);
#endif
#line 58
    if (field != 20 && g_gameModeTransitionFrames != 0) {
        g_gameModeTransitionFrames -= 1;
        SetN64_UpdateFrameTiming(session);
    }
    g_sessionUpdateCount += 1;
}

s32 SetN64_CheckTimedSessionTransition(TimedSessionTransitionView *session, f32 duration, s32 eight, s32 inputTargetMode) {
    s32 *flag = (s32 *)&g_combinedControllerProfile.pressedButtons;

    if ((*flag != 0) && (inputTargetMode != -1)) {
        session->transitionPhase = 2;
        session->transitionTarget = inputTargetMode;
        *flag = 0;
        return 1;
    }
    if ((duration * g_timedTransitionDurationScale) < session->transitionTimer) {
        session->transitionPhase = 2;
        session->transitionTarget = eight;
        return 1;
    }
    return 0;
}
