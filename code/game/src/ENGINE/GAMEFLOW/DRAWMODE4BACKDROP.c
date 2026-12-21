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

/* Clears the map-view-active flag, emits a set-color-image display list command for the current frame
 * buffer, then draws image 0x389 scaled to fill the screen dimensions over the image's returned width
 * and height, when both are nonzero. */






#include "COMMON/DISPLAY.H"

extern s32 g_hudReferenceViewportWidth;



extern void HandleSessionTransitionInput(GameSession *session, s32 cancelTarget, s32 target);

extern void ResetSessionPlayerPools(void *session, s32 count, s32 force_active);

extern void Scene_LoadLevelResources(void *table, s32 target, s32 allowTransition);

extern void SmXlate_SwitchScreen(s32 index);


/* Cinema_SetResponse_GameFlowDrawmode4backdrop: types.abi.declared: reuse existing C; propagated semantic conflicts remain named */

/* Scene_ResetTransitionViewport: types.declaration: solved callee prototype */


void ResetMode4Effects(void) {
    g_mode4TextureEffectState = 0;
    Textload_SetTextureEffect(0U);
}

void AdvanceToModeEight(struct GameSession *session) {
    s32 eight;
    eight = 8;
    CheckTimedSessionTransition(session, 12.0f, eight, eight);
}

void DrawMode4Backdrop(void) {
    s32 width;
    s32 height;

    g_geometryFogEffectEnabled = 0;
    width = 0;
    height = 0;
    OnScreen_GetImageDimensions(905, 0, &width, &height);
    if ((width != 0) && (height != 0)) {
        OnScreen_DrawSpriteResource(905, 0, 0, 0, (f32)g_hudReferenceViewportWidth / (f32)width, (f32)g_hudReferenceViewportHeight / (f32)height, 1, (0xffffff00u | (u8)(250)));
    }
}

void ResetMode5Items(s32 sessionAddress) {
    Scene_ResetTransitionViewport();
    ((s32 (*)(s32, s32))ResetPlayerItems)(sessionAddress, 90);
}

void HandleMode5Input(s32 session) {
#if __SIZEOF_POINTER__ > 4
    HandleSessionTransitionInput(GUEST_PTR(session, GameSession *), 7, 7);
#else
#line 78
    HandleSessionTransitionInput(GUEST_PTR(session, void *), 7, 7);
#endif
#line 79
}

void DrawMode5Session(s32 session) {
    DrawSessionWithAttractTimeout(GUEST_PTR(session, void *));
#line 83
    OnMode5DrawComplete(session);
}

/** Perform no operation. */
void InitializeMode6(void) {
}

/** Perform no operation. */
void UpdateMode6(void) {
}

/** Perform no operation. */
void DrawMode6(void) {
}

/** Thin wrapper calling SoundElement_SetMusicPlaybackEnabled with a fixed argument. */
void SetMode7AudioState(void) {
    SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_TITLE);
}

void HandleMode7Transition(struct GameSession *session) {
    CheckTimedSessionTransition(session, 20.0f, 9, 8);
}

#include "COMMON/INTEGERSTATE530.H"
#include "PORT/BOOT_MODES.H"

void AdvanceBootOnPress(GameSession *session) {
    extern int UI_BootTake(int step);
    extern u32 Defs_GetMemorySize(void);
    extern void Control_DisableAllControllerPaks(void);
    extern void SetTransitionTarget(GameSession *, s32);
    const s32 mode = session->mode;
    const s32 next = Boot_ModeAfter(mode, Defs_GetMemorySize() > 0x400000U && g_expansionMemoryIntroEnabled);
    if (next < 0) {
        UI_BootTake(-1);
        return;
    }
    /* The retrace callback can run before the Pak screen has opened. */
    if (mode == BOOT_MODE_PAK_PROBE && (!g_screenManager || g_screenManager->current < 0)) {
        UI_BootTake(-1);
        return;
    }
    if (!UI_BootTake(session->phase == 2 ? -1 : mode)) return;
    if (mode == BOOT_MODE_PAK_PROBE) {
        SmXlate_SwitchScreen(2);
        Control_DisableAllControllerPaks();
    } else if (mode == BOOT_MODE_FIRST_LOGO) {
        g_introExitPending = 0;
    } else if (mode == BOOT_MODE_MEMORY_NOTICE) {
        g_expansionMemoryIntroEnabled = 0;
    }
    SetTransitionTarget(session, next);
}
#line 107
void InitializeMode8Scene(void *owner) {
    ResetSessionPlayerPools(owner, 0, 0);
    Scene_LoadLevelResources(&g_world, 0, 0);
    g_gameSettings.counters.transitionActive = 0;
    extern int UI_BootSkip(void);
    extern void UI_SequenceBegin(void); extern void UI_SequenceEnd(void);
    if (!UI_BootSkip()) UI_SequenceEnd();
#line 111
    SmXlate_SwitchScreen(24);
    SoundElement_SetMusicPlaybackEnabled(MUSIC_TRACK_MENU);
}

void UpdateMode8(void) {
}

/** Thin wrapper around DrawSessionWithRoundTimeout. */
void DrawMode8Session(GameSession *session) {
    DrawSessionWithRoundTimeout(session);
}

/* ResetPlayerItems_GameFlowDrawmode4backdrop: types.abi.declared: reuse existing C; propagated semantic conflicts remain named */


                                                  /* size = 0x18 */

void ResetMode9Items(s32 sessionAddress) {
    g_modeFourFrameCounter += 1;
    Scene_ResetTransitionViewport();
    Cinema_SetResponse(0.5f);
    ResetPlayerItems(sessionAddress, 111);
}

void HandleMode9Input(s32 session) {
#if __SIZEOF_POINTER__ > 4
    HandleSessionTransitionInput(GUEST_PTR(session, GameSession *), 7, 8);
#else
#line 136
    HandleSessionTransitionInput(GUEST_PTR(session, void *), 7, 8);
#endif
#line 137
}

void DrawMode9Session(void *session) {
    DrawSessionWithAttractTimeout(session);
}

void ResetMode11Items(s32 sessionAddress) {
    Scene_ResetTransitionViewport();
    ((s32 (*)(s32, s32))ResetPlayerItems)(sessionAddress, 111);
}
