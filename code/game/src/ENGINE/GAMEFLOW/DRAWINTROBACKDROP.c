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

#include "COMMON/RECORDRECATCV1.H"

extern void ResetSessionPlayerPools(void *session, s32 count, s32 force_active);


#include "COMMON/SHARED_GAMESLOT.H"


/* Emits a set-color-image display list command for the current frame buffer, then draws image 0x388
 * scaled to fill the screen dimensions over the image's returned width and height, when both are nonzero. */


#include "COMMON/DISPLAY.H"


/* Clears g_expansionMemoryIntroEnabled when CheckTimedSessionTransition accepts its argument with 4.0 and two fours. */

/* Ports of the console, each with a Controller Pak slot. */
enum { BOOT_PAK_PORTS = 4 };

/* Mode 0 shows nothing: it probes the four Controller Pak slots, so the records of the ports stand before the game reads
 * them. No pak is disabled. */
void Session_InitializeFrontendScreenState(GameSession *gameSession) {
    g_introSelectedItem = -1;
    g_introSelectionState = 0;
    Frontend_RequestScreenMode(0);
    g_frontendScreenInitialized = 1;
    g_pakRequestLatched = 1;
    g_pakStartButtonLatched = 1;
    g_pakScanActive = 0;
    gameSession->timer = g_introInitialFadeTimer;
    for (int port = 0; port < BOOT_PAK_PORTS; ++port) {
        Note_ProbeStatus(port);
    }
}

/* Goes on to the port notice on the first tick, so the fade of the mode switch runs by itself. */
void Session_UpdateBootPakProbe(struct GameSession *session) {
    SetTransitionTarget(session, Boot_ModeAfter(BOOT_MODE_PAK_PROBE, 0));
}

/** Thin wrapper around Session_DrawSessionWithRoundTimeout. */
void Session_DrawRoundTimeoutSession(GameSession *session) {
    Session_DrawSessionWithRoundTimeout(session);
}

void Session_ResetSceneForIntro(struct GameSession *owner) {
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
    const s32 next = Boot_ModeAfter(BOOT_MODE_FIRST_LOGO, g_expansionMemoryIntroEnabled != 0);

    CheckTimedSessionTransition(session, 12.0f, next, next);
}

void Session_DrawIntroBackdrop(struct GameSession *unusedGameSession) {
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

void Session_ClearSessionPlayerPools(struct GameSession *owner) {
    ResetSessionPlayerPools(owner, 0, 0);
}

void Session_AdvanceToModeFour(struct GameSession *value) {
    if (CheckTimedSessionTransition(value, 4.0f, 4, 4) != 0) {
        g_expansionMemoryIntroEnabled = 0;
    }
}

void Session_AdvanceToModeFive(struct GameSession *session)
{
  s32 five;
  five = 5;
  CheckTimedSessionTransition(session, 14.0f, five, five);
}
