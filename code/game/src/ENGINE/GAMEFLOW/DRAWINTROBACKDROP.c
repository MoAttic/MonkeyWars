#include "PORT/SCREEN_SWITCH.H"
#include "PORT/BOOT_MODES.H"
#include "PORT/GAME_AUDIO.H"
#include "ONSCRN/HUD_DRAW.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/RENDERCOUNTERS.H"
#include <stddef.h>
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "RENDER/DRAWINTROBACKDROP.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/MENURECAT24.H"
#include "RENDER/TIMED_SESSION_TRANSITIONS.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"

void Control_DisableAllControllerPaks(void);

extern void ResetSessionPlayerPools(void *session, s32 count, s32 force_active);



#include "COMMON/SHARED_GAMESLOT.H"


extern u32 Defs_GetMemorySize(void);

/* Emits a set-color-image display list command for the current frame buffer, then draws image 0x388
 * scaled to fill the screen dimensions over the image's returned width and height, when both are nonzero. */






#include "COMMON/DISPLAY.H"



/* Clears g_expansionMemoryIntroEnabled when CheckTimedSessionTransition accepts its argument with 4.0 and two fours. */

/** Perform no work for callers at VRAM 0x80293DDC. */
void OnMode5DrawComplete(void *session) {
}

void Session_InitializeFrontendScreenState(GameSession *gameSession) {
    g_introSelectedItem = -1;
    g_introSelectionState = 0;
    Frontend_RequestScreenMode(0);
    g_frontendScreenInitialized = 1;
    g_pakRequestLatched = 1;
    g_pakStartButtonLatched = 1;
    g_pakScanActive = 0;
    gameSession->timer = g_introInitialFadeTimer;
    g_pakRecheckRequested = 1;
}

void Session_ExitSessionAndDisablePaks(void *session) {
    if (g_pakRecheckRequested != 0) {
        SetTransitionTarget(session, 1);
        Control_DisableAllControllerPaks();
    }
}

/** Thin wrapper around Session_DrawSessionWithRoundTimeout. */
void Session_DrawRoundTimeoutSession(GameSession *session) {
    Session_DrawSessionWithRoundTimeout(session);
}

void Session_ResetSceneForIntro(void *owner) {
    GameSession *session = owner;
    G_MusicPlay(0);
    g_gameSettings.counters.transitionActive = 0;
    g_gameSettings.counters.first = 0;
    g_gameSettings.defaults.enabled = 1;
    g_gameSettings.local = 0;
    g_gameSettings.mode1E = 1;
    ResetSessionPlayerPools(session, 0, 0);
    Scene_LoadLevelResources(&g_world, 0, 0);
    Pools_ResetActorPools(session->players, 1);
    session->players->rendering.monochrome = 0;
    Textload_SetTextureEffect(0);
}

void Session_AdvanceIntroForMemorySize(GameSession *session) {
    s32 eight;
    s32 call_result;
    u32 result;

    result = Defs_GetMemorySize();
    eight = 4;
    if ((result > 0x400000U) && (g_expansionMemoryIntroEnabled != 0)) {
        eight = 3;
    }
    if (session->transitionTime > g_introTransitionDelay) {
        g_introExitPending = 0;
    }
    if (g_introExitPending != 0) {
        call_result = CheckTimedSessionTransition(session, 12.0f, eight, -1);
    } else {
        call_result = CheckTimedSessionTransition(session, 12.0f, eight, eight);
    }
    if (call_result != 0) {
        g_introExitPending = 0;
    }
}

void Session_DrawIntroBackdrop(void) {
    s32 width;
    s32 height;

    width = 0;
    height = 0;
    OnScreen_GetImageDimensions(BOOT_IMAGE_FIRST_LOGO, 0, &width, &height);
    if ((width != 0) && (height != 0)) {
        /* The picture fills its contain frame of its own aspect, so the square pixel width factor of the frame is divided out. */
        OnScreen_DrawSpriteResource(BOOT_IMAGE_FIRST_LOGO, 0, 0, 0, (f32)g_hudReferenceViewportWidth / (f32)width / Hud_TextAspectScale(),(f32)g_hudReferenceViewportHeight / (f32)height, 1, (0xffffff00u | (u8)(250)));
    }
}

void Session_ClearSessionPlayerPools(void *owner) {
    ResetSessionPlayerPools(owner, 0, 0);
}

void Session_AdvanceToModeFour(struct GameSession *value) {
    if (CheckTimedSessionTransition(value, 4.0f, 4, 4) != 0) {
        g_expansionMemoryIntroEnabled = 0;
    }
}

/** Preserve the empty hook at VRAM 0x80294120. */
void Session_InitializeMode2(void) {
}

void Session_AdvanceToModeFive(struct GameSession *session)
{
  s32 five;
  five = 5;
  CheckTimedSessionTransition(session, 14.0f, five, five);
}
