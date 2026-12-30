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
void BuildAndSubmitSessionFrame(GameSession *world) {
    SessionCallback *draw;
    f32 updatedFade;
    f32 fadeLimit;
    f32 fade;
    f32 step;
    f32 speed;
    f32 fadeOutSpeed;
    f32 nextFade;
    f32 elapsed;
    s32 alpha;
    u32 previousMode;
    u64 start;
    u64 end;
    u64 duration;
    u64 startTime;
    u8 fadeMode;

    start = Game_ClockTicks();
    R_InterpGlobalBeginTick();
    startTime = start;
    ((g_currentTaskFrame) = (((Frame *)(g_gameSession.ring.current))));
#line 65
    ((Frame *)(g_currentTaskFrame))->resourceSlot = (u32)g_lightingBufferIndex;
    Cache_SelectResourceSlot(0, g_lightingBufferIndex);
    TextLoad_ResetTextureCache();
    Geometry_InitializeModelRenderState();
    Hud_FrameOpen();
    Defs_ToggleSavedFlag();
    Control_TrackControllerPakChanges();
    Camera_UpdateViewportLayoutAndBounds(g_gameSession.players);
    CommitSessionInputs(world);
    UI_BootNoticeSet(world->mode == BOOT_MODE_PORT_NOTICE);
    draw = g_sessionCallbacks[world->mode].draw;
#line 74
    if (draw != 0) {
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
    const UI_SceneStage stage = UI_SceneNextStage(UI_LAYER_MENU);
    const int page = UI_SceneOwner(UI_LAYER_MENU);
    const bool slides = page == HONORS_OWNER_AWARDS || page == HONORS_OWNER_CAREER;
    if (stage != UI_STAGE_MOVING || slides) {
        const bool complete = stage == UI_STAGE_COMPLETE || slides;
        const bool before = Cache_LoadAtOnce(true);
        Menu_DrawCharacterPreviews(complete);
        if (complete && UI_SceneSettled(UI_LAYER_MENU)) {
            Menu_DrawModels();
        }
        Menu_DrawHonorsModel();
        (void)Cache_LoadAtOnce(before);
    }
#line 77
    {
        /* The veil is not drawn into the built frame, which would step it at the build rate: the build reports its alpha
         * and every render draws the veil at the phase it stands at. */
        fadeLimit = world->timer;
        alpha = 0xFF;
        if (!(fadeLimit < 0.0f)) {
            alpha = 0;
            if (!(g_sessionFrameFadeLimit < fadeLimit)) {
                alpha = 0xFF;
                if (!(fadeLimit < 0.0f)) {
                    alpha = -1 - (s32) lroundf(fadeLimit * g_sessionFrameFadeAlphaScale);
                }
            }
        }
        /* Between the wipe of the match start notice and the match's own fade in nothing of the menu shows. */
        UI_FadeBuilt(G_PauseStartBlack() ? 255 : (u8)alpha);
    }
    if (g_selectionMessageStage != 0) {
        ClearDepthRect(world, 0, g_hudReferenceViewportWidth, 0, g_hudReferenceViewportHeight, 0);
        Hud_Fill(0.0f, 0.0f, (f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight, 0, 0, 0, 255);
        if (Game_AuthoredFrameDue()) {
            g_selectionMessageStage--;
        }
    }
    Onscrn_WarmFontCache((f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight);
    end = Game_ClockTicks();
    duration = end - startTime;
    elapsed = (f32)duration;
    rwFrameBuildSeconds = elapsed * g_frameBuildTickScale;
    if (Cache_FinishResourceSlot() != 0) {
        Game_FrameBuilt(&world->ring, ((Frame *)(g_currentTaskFrame)));
    } else {
        Game_FrameSkipped();
    }
    if (hasFadeMode(&world->phase)) {
        speed = g_sessionFrameFadeRate;
        if(world->fastFade) speed = g_sessionFrameFastFadeRate;
        fadeOutSpeed = speed;
        fadeMode = world->phase;
        if (fadeMode != 1) {
            if (fadeMode == 2) {
                fade = world->timer;
                step = 0.0f;
                if (fade > step) {
                    speed = g_frameElapsedTime;
                    updatedFade = fade - (fadeOutSpeed * speed);
                    world->timer = updatedFade;
                    if (updatedFade < step) {
                        world->timer = 0.0f;
                    }
                } else {
                    world->timer = fade - g_sessionFrameFadeHoldStep * Game_StepScale(g_frameElapsedTime);
                }
                if (world->timer < g_sessionFrameFadeTransitionThreshold) {
                    previousMode = (u32)world->mode;
                    world->mode = 20;
                    world->timer = 0;
                    world->phase = 1;
                    world->previousMode = (s32)previousMode;
                }
            }
        } else {
            step = g_frameElapsedTime;
            fade = world->timer;
            if (step < g_sessionFrameMinimumFadeStep) {
                nextFade = fade + (speed * g_sessionFrameMinimumFadeStep);
            } else {
                nextFade = fade + (speed * step);
            }
            fadeLimit = g_sessionFrameFadeMaximum;
            world->timer = nextFade;
            if (fadeLimit <= nextFade) {
                world->phase = 0;
                world->timer = fadeLimit;
                world->fastFade = 0;
            }
        }
    }
    CCinema_UpdateSequence();
}
