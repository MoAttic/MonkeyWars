#include "TYPES.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GFX.H"
#include "gbi.h"

/* Builds and submits the current frame, records its timing, and advances the fade transition. */
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/OS_TIMER_INTERRUPT_INTERNALS.H"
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
#include "RENDER/SETN64.H"
#include "RENDER/SETN64_BUILDANDSUBMITSESSIONFRAME.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "SYSTEM/TEXTLOAD_RESETTEXTURECACHE.H"
#include "SYSTEM/DEFS_TOGGLESAVEDFLAG.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "renderer/r_interp.h"
#include "gfx/n64c_dl_tags.h"
#include "PORT/NATIVE_SPAN.H"
#line 35
extern void Camera_UpdateViewportLayoutAndBounds(RaceViewportState *);
extern void SetN64_DrawColorRectangle(void *, u8 *, s32,s32,s32,s32);
#if __SIZEOF_POINTER__ > 4
extern void Onscrn_DrawHostOverlay(f32 screenWidth, f32 screenHeight);
#endif
extern void SetN64_ClearDepthRect(void *, s32,s32,s32,s32,s32);
extern void SetN64_SubmitFrameTasks(TimingWorld *,Frame *);
static __inline__ s32 hasFadeMode(u8 *mode) { return *mode != 0; }
void SetN64_BuildAndSubmitSessionFrame(TimingWorld *world) {
    u8 color[4];
    void (*draw)(TimingWorld *);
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
    u32 listBytes;
    u32 maxListBytes;
    u64 start;
    u64 end;
    u64 duration;
    u64 startTime;
    u8 fadeMode;

    start = osGetTime();
    R_InterpGlobalBeginTick();
    previousMode = (u32) start;
    startTime = start;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_currentTaskFrame, GUEST_GET(g_gameSession.ring.current, Frame *));
#else
#line 64
    g_currentTaskFrame = g_gameSession.ring.current;
#endif
#line 65
    Cache_SelectResourceSlot(0, g_lightingBufferIndex);
    TextLoad_ResetTextureCache();
    Geometry_InitializeModelRenderState();
    SetN64_BeginFrameDisplayList(world);
    /* The list opens with the tick it is built on: the renderer may translate it on a later tick. */
#if __SIZEOF_POINTER__ > 4
    gDPNoOpTag(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), N64C_DL_TAG_BUILD_TICK(R_InterpTick(R_InterpGlobal())));
#else
    gDPNoOpTag(g_displayListCursor++, N64C_DL_TAG_BUILD_TICK(R_InterpTick(R_InterpGlobal())));
#endif
    Defs_ToggleSavedFlag();
    Control_TrackControllerPakChanges();
    Camera_UpdateViewportLayoutAndBounds(&world->viewport);
    SetN64_CommitSessionInputs(world);
#if __SIZEOF_POINTER__ > 4
    draw = GUEST_GET_CB(g_sessionDrawHandlers[world->currentMode].draw, void (*)(TimingWorld *));
#else
#line 73
    draw = g_sessionDrawHandlers[world->currentMode].draw;
#endif
#line 74
    if (draw != 0) {
        draw(world);
    }
#line 77
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_currentTaskFrame, Frame *)->dual == 0) {
#else
#line 77
    if (g_currentTaskFrame->dual == 0) {
#endif
        color[0] = 0;
        color[1] = 0;
        color[2] = 0;
        fadeLimit = world->fade;
        alpha = 0xFF;
        if (!(fadeLimit < 0.0f)) {
            alpha = 0;
            if (!(g_sessionFrameFadeLimit < fadeLimit)) {
                alpha = 0xFF;
                if (!(fadeLimit < 0.0f)) {
                    alpha = ~(s32) (fadeLimit * g_sessionFrameFadeAlphaScale);
                }
            }
        }
        color[3] = alpha;
        SetN64_DrawColorRectangle(world, &color[0], 0, 0, g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
    }
    if (g_selectionMessageStage != 0) {
        if (g_selectionMessageStage == 20) {
            Frontend_AdvanceVideoMode();
        }
        SetN64_ClearDepthRect(world, 0, 480, 0, 360, 0);
#if __SIZEOF_POINTER__ > 4
        gDPSetScissorFrac(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),0,0,0,0x77C,0x59C);
#else
#line 100
        gDPSetScissorFrac(g_displayListCursor++,0,0,0,0x77C,0x59C);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetColorImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_IM_FMT_RGBA,G_IM_SIZ_16b,480,GUEST_GET(g_currentTaskFrame, Frame *)->colorImage);
#else
#line 101
        gDPSetColorImage(g_displayListCursor++,G_IM_FMT_RGBA,G_IM_SIZ_16b,480,g_currentTaskFrame->colorImage);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetCycleType(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_CYC_FILL);
#else
#line 102
        gDPSetCycleType(g_displayListCursor++,G_CYC_FILL);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),0,0,0,SHADE,0,0,0,SHADE,0,0,0,SHADE,0,0,0,SHADE);
#else
#line 103
        gDPSetCombineLERP(g_displayListCursor++,0,0,0,SHADE,0,0,0,SHADE,0,0,0,SHADE,0,0,0,SHADE);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),G_RM_NOOP,G_RM_NOOP2);
#else
#line 104
        gDPSetRenderMode(g_displayListCursor++,G_RM_NOOP,G_RM_NOOP2);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetFillColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),0x10001);
#else
#line 105
        gDPSetFillColor(g_displayListCursor++,0x10001);
#endif
#if __SIZEOF_POINTER__ > 4
        /* The video mode change's black frame (the fill word above is 0x10001) as a native fill in the list. */
        if (n64c_native_fill_wanted(0, 0, 480, 360)) {
            NATIVE_FILL_RECT(0, 0, 0, 255, 0, 0, 480, 360);
        } else
        gDPFillRectangle(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),0,0,480,360);
#else
#line 106
        gDPFillRectangle(g_displayListCursor++,0,0,480,360);
#endif
        g_selectionMessageStage--;
    }
#if __SIZEOF_POINTER__ > 4
    /* The host's overlay text (options screen, console) is the last item of the frame's list, over everything. */
    Onscrn_DrawHostOverlay((f32)g_hudReferenceViewportWidth, (f32)g_hudReferenceViewportHeight);
    gDPFullSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 109
    gDPFullSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPEndDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 110
    gSPEndDisplayList(g_displayListCursor++);
#endif
    maxListBytes = g_maximumDisplayListBytes;
#if __SIZEOF_POINTER__ > 4
    listBytes = (u8 *)GUEST_GET(g_displayListCursor, Gfx *) - GUEST_PTR(GUEST_GET(g_currentTaskFrame, Frame *)->commands, u8 *);
#else
#line 112
    listBytes = (u8 *)g_displayListCursor - (u8 *)g_currentTaskFrame->commands;
#endif
#line 113
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_currentTaskFrame, Frame *)->commandBytes = listBytes;
#else
#line 113
    g_currentTaskFrame->commandBytes = listBytes;
#endif
    if (maxListBytes < listBytes) {
        maxListBytes = listBytes;
    }
    g_maximumDisplayListBytes = maxListBytes;
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_currentTaskFrame, Frame *)->dual = 0;
#else
#line 118
    g_currentTaskFrame->dual = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(g_currentTaskFrame, Frame *)->ticks = (s32) g_frameTimingTicks;
#else
#line 119
    g_currentTaskFrame->ticks = (s32) g_frameTimingTicks;
#endif
    end = osGetTime();
    duration = ((end - startTime) << 6) / 3;
    elapsed = (f32)duration;
    rwFrameBuildSeconds = elapsed * g_frameBuildTickScale;
    if (Cache_FinishResourceSlot() != 0) {
#if __SIZEOF_POINTER__ > 4
        SetN64_SubmitFrameTasks(world, GUEST_GET(g_currentTaskFrame, Frame *));
#else
#line 125
        SetN64_SubmitFrameTasks(world, g_currentTaskFrame);
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        osSendMesg(&g_gameSchedulerMessageQueue, GUEST_WORD(OSMesg, &GUEST_GET(g_currentTaskFrame, Frame *)->done), 1);
#else
#line 127
        osSendMesg(&g_gameSchedulerMessageQueue, &g_currentTaskFrame->done, 1);
#endif
#line 128
    }
    if (hasFadeMode(&world->fadeMode)) {
        speed = g_sessionFrameFadeRate;
        if(world->fadeFast) speed = g_sessionFrameFastFadeRate;
        fadeOutSpeed = speed;
        fadeMode = world->fadeMode;
        if (fadeMode != 1) {
            if (fadeMode == 2) {
                fade = world->fade;
                step = 0.0f;
                if (fade > step) {
                    speed = g_frameElapsedTime;
                    updatedFade = fade - (fadeOutSpeed * speed);
                    world->fade = updatedFade;
                    if (updatedFade < step) {
                        world->fade = 0.0f;
                    }
                } else {
                    world->fade = fade - g_sessionFrameFadeHoldStep;
                }
                if (world->fade < g_sessionFrameFadeTransitionThreshold) {
                    previousMode = world->currentMode;
                    world->currentMode = 20;
                    world->fade = 0;
                    world->fadeMode = 1;
                    world->previousMode = previousMode;
                }
            }
        } else {
            step = g_frameElapsedTime;
            fade = world->fade;
            if (step < g_sessionFrameMinimumFadeStep) {
                nextFade = fade + (speed * g_sessionFrameMinimumFadeStep);
            } else {
                nextFade = fade + (speed * step);
            }
            fadeLimit = g_sessionFrameFadeMaximum;
            world->fade = nextFade;
            if (fadeLimit <= nextFade) {
                world->fadeMode = 0;
                world->fade = fadeLimit;
                world->fadeFast = 0;
            }
        }
    }
    CCinema_UpdateSequence();
}
