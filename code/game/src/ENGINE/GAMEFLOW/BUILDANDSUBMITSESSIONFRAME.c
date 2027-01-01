#include "COMMON/SESSION_CALLBACKS.H"
#include "TYPES.H"
#include "COMMON/GAME_SESSION.H"

/* Builds and submits the current frame, records its timing, and advances the fade transition. */
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/GROUP.H"
#include "COMMON/RESOURCELOCKSTATE.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/TRIPLE.H"
#include "CAMERA/CCINEMA_UPDATESEQUENCE.H"
#include "FRONTEND/SCREEN_VIDEO_MODE.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "PORT/GAME_LOOP.H"
#include "COMMON/FIXED_STEP.H"
#include "RENDER/BUILDANDSUBMITSESSIONFRAME.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "SYSTEM/TEXTLOAD_RESETTEXTURECACHE.H"
#include "SYSTEM/DEFS_TOGGLESAVEDFLAG.H"
#include "TYPES.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "renderer/r_interp.h"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/BOOT_MODES.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/LOAD_SOURCE.H"
#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "MENU/HONORS_MODELS.H"
#include "MENU/MENU_MODELS.H"
#include "ui/screens/match_overlay.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/honors_screens.h"
#include "ui/ui_boot_notice.h"
#include "ui/ui_fade.h"
#include "ui/ui_scene.h"
#include <math.h>
#line 35
extern void Camera_UpdateViewportLayoutAndBounds(struct ScreenMessageOwner *);
extern void Onscrn_WarmFontCache(f32 screenWidth, f32 screenHeight);
extern void ClearDepthRect(void *, s32,s32,s32,s32,s32);
static __inline__ s32 hasFadeMode(u8 *mode) { return *mode != 0; }
/* Opens the contain frame of a framed boot screen: its image's own size, or the reference viewport for a screen that
 * has no image of its own. An image with no size is a fault of the resource. */
static void BootFrame_Open(int mode) {
    const int image = Boot_ModeImage(mode);
    s32 width = (s32)g_hudReferenceViewportWidth;
    s32 height = (s32)g_hudReferenceViewportHeight;
    if (image != BOOT_IMAGE_NONE) {
        width = 0;
        height = 0;
        OnScreen_GetImageDimensions(image, 0, &width, &height);
        if (width <= 0 || height <= 0) {
            G_Fatal("the boot screen image %d of mode %d has no size", image, mode);
        }
    }
    Hud_FitBegin((uint32_t)width, (uint32_t)height);
}
/* The alpha of the veil for the time its fade stands at: full below zero, gone past the limit. */
static u8 veil_alpha(f32 timer) {
    if (timer < 0.0f) {
        return 0xFF;
    }
    if (g_sessionFrameFadeLimit < timer) {
        return 0;
    }
    return (u8)(-1 - (s32)lroundf(timer * g_sessionFrameFadeAlphaScale));
}
/* Draws the page of the mode, inside the boot screen frame for the modes that have one. */
static void draw_mode_page(GameSession *world) {
    SessionCallback *draw = g_sessionCallbacks[world->mode].draw;
    if (draw == 0) {
        return;
    }
    const int framed = Boot_ModeIsFramed((int)world->mode);
    if (framed) {
        BootFrame_Open((int)world->mode);
    }
    draw(world);
    if (framed) {
        Hud_FitEnd();
    }
}

/* The 3D of a menu page is there on the frame its consoles shut. A page whose pictures fade in after that has the bays of
 * its fighters black until they are in. The models that stand on the glass come with it, one frame after the bays, or they
 * would hang over the bare rock. Every model is read at once: a queued read would leave a bay empty for the frames after the
 * world has changed. The badge of PLAYER AWARDS and the fighter of CAREER STATS slide in and out with their console, so
 * they are there in every frame that draws their page. */
static void draw_menu_models(void) {
    const UI_SceneStage stage = UI_SceneNextStage(UI_LAYER_MENU);
    const int page = UI_SceneOwner(UI_LAYER_MENU);
    const bool slides = page == HONORS_OWNER_AWARDS || page == HONORS_OWNER_CAREER;
    if (stage == UI_STAGE_MOVING && !slides) {
        return;
    }
    const bool complete = stage == UI_STAGE_COMPLETE || slides;
    const bool before = Cache_LoadAtOnce(true);
    Menu_DrawCharacterPreviews(complete);
    if (complete && UI_SceneSettled(UI_LAYER_MENU)) {
        Menu_DrawModels();
    }
    Menu_DrawHonorsModel();
    (void)Cache_LoadAtOnce(before);
}

/* Blanks the screen for the frames a selection message holds it. */
static void draw_selection_blank(GameSession *world) {
    static float s_seconds;
    if (g_selectionMessageStage == 0) {
        s_seconds = 0.0f;
        return;
    }
    ClearDepthRect(world, 0, g_hudReferenceViewportWidth, 0, g_hudReferenceViewportHeight, 0);
    Hud_Fill(0.0f, 0.0f, (f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight, 0, 0, 0, 255);
    if (Game_TimerStep(&s_seconds, Game_StepSeconds(g_frameElapsedTime), 1.0f / 30.0f)) {
        g_selectionMessageStage--;
    }
}

/* Counts the fade out down, holds past zero and then changes to mode twenty. */
static void step_fade_out(GameSession *world, f32 speed) {
    const f32 fade = world->timer;
    if (fade > 0.0f) {
        const f32 faded = fade - (speed * g_frameElapsedTime);
        world->timer = faded;
        if (faded < 0.0f) {
            world->timer = 0.0f;
        }
    } else {
        world->timer = fade - g_sessionFrameFadeHoldStep * Game_StepScale(g_frameElapsedTime);
    }
    if (world->timer < g_sessionFrameFadeTransitionThreshold) {
        const u32 previousMode = (u32)world->mode;
        world->mode = 20;
        world->timer = 0;
        world->phase = 1;
        world->previousMode = (s32)previousMode;
    }
}

/* Counts the fade in up, by no less than the smallest step, until it is full. */
static void step_fade_in(GameSession *world, f32 speed) {
    const f32 step = g_frameElapsedTime;
    const f32 fade = world->timer;
    f32 nextFade;
    if (step < g_sessionFrameMinimumFadeStep) {
        nextFade = fade + (speed * g_sessionFrameMinimumFadeStep);
    } else {
        nextFade = fade + (speed * step);
    }
    const f32 fadeLimit = g_sessionFrameFadeMaximum;
    world->timer = nextFade;
    if (fadeLimit <= nextFade) {
        world->phase = 0;
        world->timer = fadeLimit;
        world->fastFade = 0;
    }
}

static void step_fade(GameSession *world) {
    if (!hasFadeMode(&world->phase)) {
        return;
    }
    f32 speed = g_sessionFrameFadeRate;
    if (world->fastFade) {
        speed = g_sessionFrameFastFadeRate;
    }
    const u8 fadeMode = world->phase;
    if (fadeMode == 1) {
        step_fade_in(world, speed);
    } else if (fadeMode == 2) {
        step_fade_out(world, speed);
    }
}

void BuildAndSubmitSessionFrame(GameSession *world) {
    const u64 startTime = Game_ClockTicks();
    R_InterpGlobalBeginTick();
    ((g_currentTaskFrame) = (((Frame *)(g_gameSession.ring.current))));
    ((Frame *)(g_currentTaskFrame))->resourceSlot = (u32)g_lightingBufferIndex;
    Cache_SelectResourceSlot(0, g_lightingBufferIndex);
    TextLoad_ResetTextureCache();
    Geometry_InitializeModelRenderState();
    Hud_FrameOpen();
    MatchOverlay_Clear(); /* each view of the match shows its own again in the frame that draws it */
    Defs_ToggleSavedFlag();
    Control_TrackControllerPakChanges();
    Camera_UpdateViewportLayoutAndBounds(g_gameSession.players);
    CommitSessionInputs(world);
    UI_BootNoticeSet(world->mode == BOOT_MODE_PORT_NOTICE);
    draw_mode_page(world);
    draw_menu_models();
    /* The veil is not drawn into the built frame, which would step it at the build rate: the build reports its alpha
     * and every render draws the veil at the phase it stands at. Between the wipe of the match start notice and the
     * match's own fade in nothing of the menu shows. */
    UI_FadeBuilt(G_PauseStartBlack() ? 255 : veil_alpha(world->timer));
    draw_selection_blank(world);
    Onscrn_WarmFontCache((f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight);
    rwFrameBuildSeconds = (f32)(Game_ClockTicks() - startTime) * g_frameBuildTickScale;
    if (Cache_FinishResourceSlot() != 0) {
        Game_FrameBuilt(&world->ring, ((Frame *)(g_currentTaskFrame)));
    } else {
        Game_FrameSkipped();
    }
    step_fade(world);
    CCinema_UpdateSequence();
}
