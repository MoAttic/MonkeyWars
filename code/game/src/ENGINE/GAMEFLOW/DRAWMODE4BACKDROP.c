#include "PORT/SCREEN_SWITCH.H"
#include "PORT/GAME_FAIL.H"
#include "motech/status.h"
#include "PORT/MENU_SEAM.H"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/BOOT_SEQUENCE.H"
#include "PORT/BOOT_MODES.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "RENDER/TIMED_SESSION_TRANSITIONS.H"
#include "RENDER/DRAWMODE4BACKDROP.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "ui/screens/title_state.h"
#include "ui/ui_screen.h"

/* Clears the map-view-active flag, emits a set-color-image display list command for the current frame
 * buffer, then draws image 0x389 scaled to fill the screen dimensions over the image's returned width
 * and height, when both are nonzero. */






#include "COMMON/DISPLAY.H"

extern s32 g_hudReferenceViewportWidth;



extern void HandleSessionTransitionInput(GameSession *session, s32 cancelTarget, s32 target);

extern void ResetSessionPlayerPools(void *session, s32 count, s32 force_active);

extern void Scene_LoadLevelResources(void *table, s32 target, s32 allowTransition);



/* Cinema_SetResponse_GameFlowDrawmode4backdrop: types.abi.declared: reuse existing C; propagated semantic conflicts remain named */

/* Scene_ResetTransitionViewport: types.declaration: solved callee prototype */


void Session_ResetMode4Effects(struct GameSession *unusedGameSession) {
    g_mode4TextureEffectState = 0;
    Textload_SetTextureEffect(0U);
}

void Session_AdvanceToModeEight(struct GameSession *session) {
    s32 eight;
    eight = 8;
    CheckTimedSessionTransition(session, 12.0f, eight, eight);
}

void Session_DrawMode4Backdrop(struct GameSession *unusedGameSession) {
    s32 width;
    s32 height;

    g_geometryFogEffectEnabled = 0;
    width = 0;
    height = 0;
    OnScreen_GetImageDimensions(BOOT_IMAGE_SECOND_LOGO, 0, &width, &height);
    if ((width != 0) && (height != 0)) {
        /* The picture fills its contain frame of its own aspect, so the square pixel width factor of the frame is divided out. */
        OnScreen_DrawSpriteResource(BOOT_IMAGE_SECOND_LOGO, 0, 0, 0, (f32)g_hudReferenceViewportWidth / (f32)width / Hud_TextAspectScale(),(f32)g_hudReferenceViewportHeight / (f32)height, 1, (0xffffff00u | (u8)(250)));
    }
}

void Session_ResetMode5Items(struct GameSession *sessionAddress) {
    Scene_ResetTransitionViewport();
    ResetPlayerItems(sessionAddress, 90);
}

void Session_HandleMode5Input(struct GameSession *session) {
    HandleSessionTransitionInput(((GameSession *)(session)), 7, 7);
#line 79
}

void Session_DrawMode5Session(struct GameSession *session) {
    DrawSessionWithAttractTimeout(((void *)(session)));
#line 83
    OnMode5DrawComplete(session);
}

/** Perform no operation. */
void Session_InitializeMode6(struct GameSession *unusedGameSession) {
}

/** Holds the port notice as long as the first logo and leaves for it. */
void Session_UpdateMode6(struct GameSession *session) {
    CheckTimedSessionTransition(session, 12.0f, BOOT_MODE_FIRST_LOGO, BOOT_MODE_FIRST_LOGO);
}

/** The port notice is drawn by the UI under the fade veil, so the built frame stays empty. */
void Session_DrawMode6(struct GameSession *unusedGameSession) {
}

/** Thin wrapper calling SoundElement_SetMusicPlaybackEnabled with a fixed argument. */
void Session_SetMode7AudioState(struct GameSession *unusedGameSession) {
    G_MusicPlay(MUSIC_TRACK_TITLE);
}

void Session_HandleMode7Transition(struct GameSession *session) {
    CheckTimedSessionTransition(session, 20.0f, 9, 8);
}

#include "COMMON/INTEGERSTATE530.H"
#include "PORT/BOOT_MODES.H"

void AdvanceBootOnPress(GameSession *session) {
    extern u32 Defs_GetMemorySize(void);
    extern void SetTransitionTarget(GameSession *, s32);
    const s32 mode = session->mode;
    const s32 next = Boot_ModeAfter(mode, Defs_GetMemorySize() > 0x400000U && g_expansionMemoryIntroEnabled);
    if (next < 0) {
        (void)G_BootTake(-1);
        return;
    }
    /* The retrace callback can run before the Pak screen has opened. */
    if (mode == BOOT_MODE_PAK_PROBE && (!g_screenManager || g_screenManager->current < 0)) {
        (void)G_BootTake(-1);
        return;
    }
    if (!G_BootTake(session->phase == 2 ? -1 : mode)) return;
    if (mode == BOOT_MODE_PAK_PROBE) {
        G_ScreenSwitch(2);
    } else if (mode == BOOT_MODE_FIRST_LOGO) {
        g_introExitPending = 0;
    } else if (mode == BOOT_MODE_MEMORY_NOTICE) {
        g_expansionMemoryIntroEnabled = 0;
    }
    SetTransitionTarget(session, next);
}
#line 107
void Session_InitializeMode8Scene(struct GameSession *owner) {
    ResetSessionPlayerPools(owner, 0, 0);
    Scene_LoadLevelResources(&g_world, 0, 0);
    g_gameSettings.counters.transitionActive = 0;
    /* The boot ends here, skipped or not: a sequence that opens on an unfinished boot, such as the camera of the first
     * match, takes no press. */
    const bool skipped = G_BootSkip();
    G_SequenceEnd();
#line 111
    /* The veil is opaque on this tick, so the press page replaces whatever stands with no screen change of its own. */
    const int cut = UI_ScreenCut(TITLE_OWNER_PRESS, UI_CUT_SETTLED);
    if (cut != MOTECH_OK) G_Fatal("the title mode could not cut to the press page: status %d", cut);
    TitleWhoosh_Reset();
    if (skipped) {
        /* A skipped intro takes the title's press itself and lands on the main menu. */
        const int status = G_MenuTitleSkip();
        if (status != MOTECH_OK) G_Fatal("the skipped intro could not open the main menu: status %d", status);
    }
    G_MusicPlay(MUSIC_TRACK_MENU);
}

void Session_UpdateMode8(struct GameSession *unusedGameSession) {
}

/** Thin wrapper around Session_DrawSessionWithRoundTimeout. */
void Session_DrawMode8Session(GameSession *session) {
    Session_DrawSessionWithRoundTimeout(session);
}

/* ResetPlayerItems_GameFlowDrawmode4backdrop: types.abi.declared: reuse existing C; propagated semantic conflicts remain named */


                                                  /* size = 0x18 */

void Session_ResetMode9Items(struct GameSession *sessionAddress) {
    g_modeFourFrameCounter += 1;
    Scene_ResetTransitionViewport();
    Cinema_SetResponse(0.5f);
    ResetPlayerItems(sessionAddress, 111);
}

void Session_HandleMode9Input(struct GameSession *session) {
    HandleSessionTransitionInput(((GameSession *)(session)), 7, 8);
#line 137
}

void Session_DrawMode9Session(struct GameSession *session) {
    DrawSessionWithAttractTimeout(session);
}

void Session_ResetMode11Items(struct GameSession *sessionAddress) {
    Scene_ResetTransitionViewport();
    ResetPlayerItems(sessionAddress, 111);
}
