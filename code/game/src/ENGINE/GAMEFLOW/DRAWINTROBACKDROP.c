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

#include "COMMON/RECORDRECATCV1.H"
#include "ui/screens/pak_boot.h"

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

extern s32 Note_IsChannelReady(s32 index);

/* Looks at one Controller Pak slot with the cartridge's own probe and says what it found. A slot whose pak reads, or whose
 * channel is ready, is READY. A pak that is damaged, full or not a Controller Pak is UNUSABLE. A slot with no pak is ABSENT.
 * The probe leaves the pak enabled: the slots stay as the game found them. */
static PakBootResult Session_ProbePakSlot(int port) {
    Note_ProbeStatus(port);
    const s32 status = Note_GetStatus(port);
    if (status == 0 || Note_IsChannelReady(port)) {
        return PAK_BOOT_READY;
    }
    if (status == -1 || status == -3 || status == -4) {
        return PAK_BOOT_UNUSABLE;
    }
    return PAK_BOOT_ABSENT;
}

/* Mode 0 is the Accessing Controller Pak screen: it opens, and the probe visits the four slots one after the other. */
void Session_InitializeFrontendScreenState(GameSession *gameSession) {
    g_introSelectedItem = -1;
    g_introSelectionState = 0;
    Frontend_RequestScreenMode(0);
    g_frontendScreenInitialized = 1;
    g_pakRequestLatched = 1;
    g_pakStartButtonLatched = 1;
    g_pakScanActive = 0;
    gameSession->timer = g_introInitialFadeTimer;
    g_pakRecheckRequested = 0;
    PakBoot_Begin();
    G_ScreenSwitch(PAK_BOOT_OWNER);
}

/* Runs the probe a tick. Once all four slots were looked at the screen closes and the boot goes on to the port
 * notice (BOOT_MODE_PORT_NOTICE). No pak is disabled. */
void Session_UpdateBootPakProbe(struct GameSession *session) {
    if (g_pakRecheckRequested == 0) {
        if (PakBoot_Tick(Session_ProbePakSlot)) {
            g_pakRecheckRequested = 1;
        }
        return;
    }
    if (g_pakRecheckRequested == 1) {
        /* Once: the screen closes and the transition target is set, then the fade out of the mode runs by itself. */
        g_pakRecheckRequested = 2;
        G_ScreenSwitch(2);
        SetTransitionTarget(session, Boot_ModeAfter(BOOT_MODE_PAK_PROBE, 0));
    }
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

/** Preserve the empty hook at VRAM 0x80294120. */
void Session_InitializeMode2(struct GameSession *unusedGameSession) {
}

void Session_AdvanceToModeFive(struct GameSession *session)
{
  s32 five;
  five = 5;
  CheckTimedSessionTransition(session, 14.0f, five, five);
}
