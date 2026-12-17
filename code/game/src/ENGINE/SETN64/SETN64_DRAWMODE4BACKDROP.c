#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/AIPROFILE.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "RENDER/TIMED_SESSION_TRANSITIONS.H"
#include "RENDER/SETN64_DRAWMODE4BACKDROP.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"

/* Clears the map-view-active flag, emits a set-color-image display list command for the current frame
 * buffer, then draws image 0x389 scaled to fill the screen dimensions over the image's returned width
 * and height, when both are nonzero. */





#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 23
extern Gfx *g_displayListCursor;
#endif

#include "COMMON/DISPLAY.H"

extern s32 g_hudReferenceViewportWidth;



extern void SetN64_HandleSessionTransitionInput(GameSession *session, s32 cancelTarget, s32 target);

extern void SetN64_ResetSessionPlayerPools(void *session, s32 count, s32 force_active);

extern void Scene_LoadLevelResources(void *table, s32 target, s32 allowTransition);

extern void SmXlate_SwitchScreen(s32 index);


/* Cinema_SetResponse_Setn64Drawmode4backdrop: types.abi.declared: reuse existing C; propagated semantic conflicts remain named */

/* Scene_ResetTransitionViewport: types.declaration: solved callee prototype */


void SetN64_ResetMode4Effects(void) {
    g_mode4TextureEffectState = 0;
    Textload_SetTextureEffect(0U);
}

void SetN64_AdvanceToModeEight(struct GameSession *session) {
    s32 eight;
    eight = 8;
    SetN64_CheckTimedSessionTransition(session, 12.0f, eight, eight);
}

void SetN64_DrawMode4Backdrop(void) {
    s32 width;
    s32 height;
    Gfx *cmd;

    g_geometryFogEffectEnabled = 0;
    width = 0;
    height = 0;
#if __SIZEOF_POINTER__ > 4
    gDPSetColorImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, g_hudReferenceViewportWidth, (u32)GUEST_GET(g_currentRenderFrame, Frame *)->colorImage);
#else
#line 64
    gDPSetColorImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, g_hudReferenceViewportWidth, (u32)g_currentRenderFrame->colorImage);
#endif
    OnScreen_GetImageDimensions(905, 0, &width, &height);
    if ((width != 0) && (height != 0)) {
        Onscrn_SetupSpriteMode(250);
        OnScreen_DrawSpriteResource(905, 0, 0, 0, (f32)g_hudReferenceViewportWidth / (f32)width, (f32)g_hudReferenceViewportHeight / (f32)height, 1);
    }
}

void SetN64_ResetMode5Items(s32 sessionAddress) {
    Scene_ResetTransitionViewport();
    ((s32 (*)(s32, s32))SetN64_ResetPlayerItems)(sessionAddress, 90);
}

void SetN64_HandleMode5Input(s32 session) {
#if __SIZEOF_POINTER__ > 4
    SetN64_HandleSessionTransitionInput(GUEST_PTR(session, GameSession *), 7, 7);
#else
#line 78
    SetN64_HandleSessionTransitionInput(GUEST_PTR(session, void *), 7, 7);
#endif
#line 79
}

void SetN64_DrawMode5Session(s32 session) {
    SetN64_DrawSessionWithAttractTimeout(GUEST_PTR(session, void *));
#line 83
    SetN64_OnMode5DrawComplete(session);
}

/** Perform no operation. */
void SetN64_InitializeMode6(void) {
}

/** Perform no operation. */
void SetN64_UpdateMode6(void) {
}

/** Perform no operation. */
void SetN64_DrawMode6(void) {
}

/** Thin wrapper calling SoundElement_SetMusicPlaybackEnabled with a fixed argument. */
void SetN64_SetMode7AudioState(void) {
    SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_TITLE);
}

void SetN64_HandleMode7Transition(struct GameSession *session) {
    SetN64_CheckTimedSessionTransition(session, 20.0f, 9, 8);
}

#if RAGE_NATIVE_SETTINGS
#include "COMMON/INTEGERSTATE530.H"
#include "PORT/BOOT_MODES.H"

void SetN64_AdvanceBootOnPress(GameSession *session) {
    extern int n64c_menu_boot_take(int step);
    extern u32 Defs_GetMemorySize(void);
    extern void Control_DisableAllControllerPaks(void);
    extern void SetN64_SetTransitionTarget(GameSession *, s32);
    const s32 mode = session->mode;
    const s32 next = Boot_ModeAfter(mode, Defs_GetMemorySize() > 0x400000U && g_expansionMemoryIntroEnabled);
    if (next < 0) {
        n64c_menu_boot_take(-1);
        return;
    }
    /* The retrace callback can run before the Pak screen has opened. */
    if (mode == BOOT_MODE_PAK_PROBE && (!g_screenManager || g_screenManager->current < 0)) {
        n64c_menu_boot_take(-1);
        return;
    }
    if (!n64c_menu_boot_take(session->phase == 2 ? -1 : mode)) return;
    if (mode == BOOT_MODE_PAK_PROBE) {
        SmXlate_SwitchScreen(2);
        Control_DisableAllControllerPaks();
    } else if (mode == BOOT_MODE_FIRST_LOGO) {
        g_introExitPending = 0;
    } else if (mode == BOOT_MODE_MEMORY_NOTICE) {
        g_expansionMemoryIntroEnabled = 0;
    }
    SetN64_SetTransitionTarget(session, next);
}
#endif
#line 107
void SetN64_InitializeMode8Scene(void *owner) {
    SetN64_ResetSessionPlayerPools(owner, 0, 0);
    Scene_LoadLevelResources(&g_world, 0, 0);
    g_gameSettings.counters.transitionActive = 0;
#if RAGE_NATIVE_SETTINGS
    extern int n64c_menu_boot_skip(void);
    extern void n64c_menu_sequence_begin(void); extern void n64c_menu_sequence_end(void);
    if (!n64c_menu_boot_skip()) n64c_menu_sequence_end();
#endif
#line 111
    SmXlate_SwitchScreen(24);
    SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_MENU);
}

void SetN64_UpdateMode8(void) {
}

/** Thin wrapper around SetN64_DrawSessionWithRoundTimeout. */
void SetN64_DrawMode8Session(GameSession *session) {
    SetN64_DrawSessionWithRoundTimeout(session);
}

/* SetN64_ResetPlayerItems_Setn64Drawmode4backdrop: types.abi.declared: reuse existing C; propagated semantic conflicts remain named */


                                                  /* size = 0x18 */

void SetN64_ResetMode9Items(s32 sessionAddress) {
    g_modeFourFrameCounter += 1;
    Scene_ResetTransitionViewport();
    Cinema_SetResponse(0.5f);
    SetN64_ResetPlayerItems(sessionAddress, 111);
}

void SetN64_HandleMode9Input(s32 session) {
#if __SIZEOF_POINTER__ > 4
    SetN64_HandleSessionTransitionInput(GUEST_PTR(session, GameSession *), 7, 8);
#else
#line 136
    SetN64_HandleSessionTransitionInput(GUEST_PTR(session, void *), 7, 8);
#endif
#line 137
}

void SetN64_DrawMode9Session(void *session) {
    SetN64_DrawSessionWithAttractTimeout(session);
}

void SetN64_ResetMode11Items(s32 sessionAddress) {
    Scene_ResetTransitionViewport();
    ((s32 (*)(s32, s32))SetN64_ResetPlayerItems)(sessionAddress, 111);
}
