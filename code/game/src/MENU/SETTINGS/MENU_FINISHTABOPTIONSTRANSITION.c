#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "COMMON/MENU_UI_PROVIDERS.H"
#include "COMMON/WORLD.H"
#include "COMMON/MENU_INITIALIZEOPTIONSSCENE.H"
#include "TYPES.H"
#include "SYSTEM/SOUND_CONTEXT_MUSIC_AND_VOICE_CONTROL.H"
#include "FRONTEND/MENUIMAGE.H"
#include "FRONTEND/SCREEN.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/GFX.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/INTEGERSTATE530.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "RESMGR/X_PLUS.H"
#include "PORT/NATIVE_OPTIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "ui/n64c_design.h"
#if __SIZEOF_POINTER__ > 4
#include "renderer/r_interp.h"
#endif
#include "gbi.h"

#undef g_fallbackScreenMessageEmitter
extern unsigned char g_fallbackScreenMessageEmitter[];
#define g_fallbackScreenMessageEmitter STORAGE_VIEW(g_fallbackScreenMessageEmitter, MenuModelScreen [])
extern s32 g_hudReferenceViewportWidth;
/* Actor flag Gobjinst_DrawVisibleCachedActor reads to skip match-world frustum culling. */
#define PAUSE_BAY_NO_CULL 0x200000
/* N64 RSP G_MAXZ full Z scale, matching SetN64 full-screen viewport setup. */
#define PAUSE_BAY_Z_SCALE 1023
typedef struct {
    s16 vscale[4];
    s16 vtrans[4];
} PauseBayVp;
extern s32 g_lightingBufferIndex;
extern f32 Gu_Sinf(f32);
extern f32 Math_Cosf(f32);
extern f32 Gu_Sqrtf(f32);
extern f32 Graphu64_ArcCos(f32);
extern void Graphu64_ClampMatrixToFixedRange(f32 *);
extern void GraphU64_PackFixedMatrix(f32 *, void *);
extern void guPerspectiveF(f32 mf[4][4], u16 *perspNorm, f32 fovy, f32 aspect, f32 near, f32 far, f32 scale);
extern void SetN64_ClearDepthRect(void *unused, s32 ulx, s32 lrx, s32 uly, s32 lry, s32 interlaced);
extern void *Cache_AllocateMemory(s32 size);
extern void Preview_DrawModelPreview(ModelPreview *);
extern void Preview_SetProjectionOverride(void *mtx);
extern s32 Menu_IsDispatchingTopScreen(void);

/* The live breathing character in the pause console's upper-left bay, the model Character Select and the Trial Catalog
 * show in theirs. Uses the exact frontend menu camera lens (CAMERA.c:1067-1140) in its own dedicated guest projection
 * buffer so it never collides with the paused match or lower-bay arena camera, framing all 19 characters head and torso
 * identically to Character Select and Trial Catalog beside the stacked weapon icons. */
static void *s_bay_model;
static PauseBayVp *s_bay_vp;
static void *s_bay_proj;
static int s_bay_character = -1;
static int s_bay_frame_width, s_bay_frame_height; /* the screen the model was started for */

void Menu_ReleasePauseBayModel(void) {
    if (s_bay_model != 0) {
        Cache_FreeMemory(s_bay_model);
        s_bay_model = 0;
    }
    if (s_bay_vp != 0) {
        Cache_FreeMemory(s_bay_vp);
        s_bay_vp = 0;
    }
    if (s_bay_proj != 0) {
        Cache_FreeMemory(s_bay_proj);
        s_bay_proj = 0;
    }
    s_bay_character = -1;
    NativeOptions_ResetPauseBay();
}

/* 1 when the page is the screen on top with no options page sliding over it, the only time its bay shows. */
static int pause_bay_visible(void) {
    return Menu_IsDispatchingTopScreen() != 0 && GetMenuScreenOwner() == GAME_PAGE_TAB_OPTIONS &&
           NativeOptions_TabSubmenuTransitionActive() == 0;
}

static void pause_bay_start(ModelPreview *preview, int character, int row) {
    CVector3 scale;
    const struct PlayerSettingsOptionRow *record = &g_characterPortraitRecords[row];
    MenuModelScreen *view = g_fallbackScreenMessageEmitter;
    const f32 viewWidth = view->width;
    const f32 viewHeight = view->height;
    const Matrix savedCamera = view->camera;
    int i;

    scale.x = record->scale[0];
    scale.y = record->scale[0];
    scale.z = record->scale[0];
    /* Match Frontend's 1:1 preview scale ratio and identity camera regardless of match resolution. */
    view->width = (f32)g_hudReferenceViewportWidth;
    view->height = (f32)g_hudReferenceViewportHeight;
    for (i = 0; i < 16; i++) {
        view->camera.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
    }
    Preview_InitModelPreview(preview, 9, character + 911, 75, 24000, scale, record->position[0], record->distance[0],
                             record->light[0]);
    view->camera = savedCamera;
    view->width = viewWidth;
    view->height = viewHeight;
    s_bay_character = character;
    s_bay_frame_width = g_screenDrawWidth;
    s_bay_frame_height = g_screenDrawHeight;
}

static void pause_bay_clip(s32 left, s32 top, s32 right, s32 bottom) {
#if __SIZEOF_POINTER__ > 4
    gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, left, top, right, bottom);
#else
    gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, left, top, right, bottom);
#endif
}

/* Draws the bay model for one frame. Menu_AnimateTabOptionsMenu calls it every frame the page is up. */
void Menu_DrawPauseBayModel(void) {
    int row = -1;
    int character;
    ModelPreview *preview;

    if (!pause_bay_visible()) {
        return;
    }
    character = NativeOptions_GetPauseCharacter(&row);
    if (character < 0) {
        return;
    }
    if (s_bay_model == 0) {
        s_bay_model = Cache_AllocateMemory((s32)sizeof(ModelPreview));
        if (s_bay_model == 0) {
            return;
        }
        XPlus_FillMemory(s_bay_model, 0, sizeof(ModelPreview));
        s_bay_character = -1;
    }
    if (s_bay_vp == 0) {
        s_bay_vp = (PauseBayVp *)Cache_AllocateMemory((s32)sizeof(PauseBayVp));
        if (s_bay_vp == 0) {
            return;
        }
    }
    if (s_bay_proj == 0) {
        s_bay_proj = Cache_AllocateMemory(64);
        if (s_bay_proj == 0) {
            return;
        }
    }
    preview = (ModelPreview *)s_bay_model;
    if (s_bay_character != character || s_bay_frame_width != g_screenDrawWidth || s_bay_frame_height != g_screenDrawHeight) {
        pause_bay_start(preview, character, row);
    }
    g_menuModelFillEnabled = 0;
    {
        /* Volatile stores: guest storage is not 16 byte aligned, and the compiler would merge four plain stores into one
         * aligned vector store. */
        volatile f32 *fill = g_menuModelFillColor;
        fill[0] = 255.0f;
        fill[1] = 255.0f;
        fill[2] = 255.0f;
        fill[3] = 255.0f;
    }
    {
        /* Exact Frontend menu preview projection (CAMERA.c:1067-1140) packed into dedicated s_bay_proj with identity view,
         * origin camera position (full LOD), and full-frame viewport so g_characterPortraitRecords[row] frames every
         * character identically to Character Select and Trial Catalog without colliding with the lower-bay arena camera. */
        MenuModelScreen *view = g_fallbackScreenMessageEmitter;
        GameplayCamera *cam = (GameplayCamera *)(void *)view;
        const Matrix gameplayCamera = view->camera;
        const CVector3 gameplayPos = cam->position;
        const s32 savedPaused = g_gameSession.clockPaused;
        const f32 rad = N64C_DESIGN_MENU_CAMERA_FOV_DEG * 0.017453294f;
        const f32 vslope = (Gu_Sinf(rad) / Math_Cosf(rad)) * N64C_DESIGN_MENU_CAMERA_SLOPE_SCALE / N64C_DESIGN_ASPECT;
        const f32 fovy = Graphu64_ArcCos(Gu_Sqrtf(1.0f / (vslope * vslope + 1.0f))) * 57.295776f;
        f32 proj[4][4];
        int bay[4];
        int i;

        if (!NativeOptions_PauseBayRect(g_screenDrawWidth, g_screenDrawHeight, bay)) {
            return;
        }
        guPerspectiveF(proj, 0, fovy, N64C_DESIGN_ASPECT, N64C_DESIGN_MENU_CAMERA_NEAR, N64C_DESIGN_MENU_CAMERA_FAR, 1.0f);
        /* Frontend camera composes with scale(-1, 1, 1): negate column 0 of the projection matrix. */
        for (i = 0; i < 4; i++) {
            proj[i][0] = -proj[i][0];
        }
        Graphu64_ClampMatrixToFixedRange(&proj[0][0]);
        GraphU64_PackFixedMatrix(&proj[0][0], s_bay_proj);
#if __SIZEOF_POINTER__ > 4
        R_InterpGlobalRecord((uint64_t)(uintptr_t)s_bay_proj, R_INTERP_CAMERA_PROJ, 0,
                             (uint64_t)0x50415553u, (uintptr_t)s_bay_proj,
                             (const float *)proj, R_INTERP_FLAG_SNAP);
#endif
        for (i = 0; i < 16; i++) {
            view->camera.m[i] = (i % 5 == 0) ? 1.0f : 0.0f;
        }
        cam->position.x = 0.0f;
        cam->position.y = 0.0f;
        cam->position.z = 0.0f;
        s_bay_vp->vscale[0] = (s16)(g_screenDrawWidth * 2);
        s_bay_vp->vscale[1] = (s16)(g_screenDrawHeight * 2);
        s_bay_vp->vscale[2] = PAUSE_BAY_Z_SCALE;
        s_bay_vp->vscale[3] = 0;
        s_bay_vp->vtrans[0] = (s16)(g_screenDrawWidth * 2);
        s_bay_vp->vtrans[1] = (s16)(g_screenDrawHeight * 2);
        s_bay_vp->vtrans[2] = 0;
        s_bay_vp->vtrans[3] = 0;
#if __SIZEOF_POINTER__ > 4
        gSPViewport(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), s_bay_vp);
#else
        gSPViewport(g_displayListCursor++, s_bay_vp);
#endif
        preview->sub190.flags |= PAUSE_BAY_NO_CULL;
        SetN64_ClearDepthRect(0, bay[0], bay[2], bay[1], bay[3], 0);
        pause_bay_clip(bay[0], bay[1], bay[2], bay[3]);
        g_gameSession.clockPaused = 0;
        Preview_SetProjectionOverride(s_bay_proj);
        Preview_DrawModelPreview(preview);
        Preview_SetProjectionOverride(0);
        g_gameSession.clockPaused = savedPaused;
        cam->position = gameplayPos;
        view->camera = gameplayCamera;
    }
    pause_bay_clip(0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
}

/* Event callback for the match setup screen g_optionsShortcutScreen: on event 1 with the screen in state 1 it
   advances it, and once it reaches state 2 either goes back (choice 0: resets the mode, shows the
   item and queues sound 0x259 past g_selectedLevelId) or starts the match (choice 1: picks the arena,
   clears the pause word, then either sets the mode from the settings and active human players or
   stops the match objects and calls Stage_StartConfiguredMatch). Returns zero. */






#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_optionsShortcutScreen;
#else
#line 22
extern GUEST_PTR_FIELD(void *) g_optionsShortcutScreen;
#define g_optionsShortcutScreen STORAGE_VIEW(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)
#endif







extern s32 Frontend_GetMenuImageState(struct ScreenMenuFinishTabOptionsTransition *);
extern void Frontend_DrawMenuImage(struct ScreenMenuFinishTabOptionsTransition *);
extern void Widget_SetWidgetFlag08(void *, s32);
extern s32 Track_RequestTrackByKey(s32);
extern void MarkMenuEventHandled(void);

extern void Tsmos_RequestFrontendShutdown(void);
extern void Pools_ResetActorPools(void *, s32);
extern void Player_InitializePlayerPool(void *, s32, s32);
extern void Scene_LoadLevelResources(void *, s32, s32);
extern void Stage_StartConfiguredMatch(void);




s32 Menu_FinishTabOptionsTransition(void *item, s32 unused1, s32 event) {
    s32 state;
    s32 humans;
    s32 i;
    Shared_Game *settings;
    u8 *player;
    s32 *pause;

    if (event == 1) {
#if __SIZEOF_POINTER__ > 4
        state = Frontend_GetMenuImageState(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *));
#else
#line 54
        state = Frontend_GetMenuImageState(g_optionsShortcutScreen);
#endif
        if (state != event) {
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        Frontend_DrawMenuImage(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *));
#else
#line 58
        Frontend_DrawMenuImage(g_optionsShortcutScreen);
#endif
#if __SIZEOF_POINTER__ > 4
        Frontend_AdvanceMenuImageTransition(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *));
#else
#line 59
        Frontend_AdvanceMenuImageTransition(g_optionsShortcutScreen);
#endif
#if __SIZEOF_POINTER__ > 4
        if (Frontend_GetMenuImageState(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)) != 2) {
#else
#line 60
        if (Frontend_GetMenuImageState(g_optionsShortcutScreen) != 2) {
#endif
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->choice != 0 && GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->choice != state) {
#else
#line 63
        if (g_optionsShortcutScreen->choice != 0 && g_optionsShortcutScreen->choice != state) {
#endif
            return 0;
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->choice == 0) {
#else
#line 66
        if (g_optionsShortcutScreen->choice == 0) {
#endif
            Frontend_RequestScreenMode(0);
            Widget_SetWidgetFlag08(item, 1);
            Track_RequestTrackByKey(g_selectedLevelId + 601);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->targetD8 = -1;
#else
#line 70
            g_cinemaSequenceState->targetD8 = -1;
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(g_cinemaSequenceState, Shared_MenuContext *)->state3C = state;
#else
#line 71
            g_cinemaSequenceState->state3C = state;
#endif
        } else {
            MarkMenuEventHandled();
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->arena == 0 && SoundElement_GetMusicPlaybackEnabled() != 0) {
#else
#line 74
            if (g_optionsShortcutScreen->arena == 0 && SoundElement_GetMusicPlaybackEnabled() != 0) {
#endif
                SoundElement_SetMusicPlaybackEnabled(Graphu64_NextRandom() % MUSIC_TRACK_RESULTS_COUNT + MUSIC_TRACK_RESULTS_FIRST);
            } else {
#if __SIZEOF_POINTER__ > 4
                SoundElement_SetMusicPlaybackEnabled(GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->arena);
#else
#line 77
                SoundElement_SetMusicPlaybackEnabled(g_optionsShortcutScreen->arena);
#endif
            }
            pause = &g_frontendScreenStatus.status[7];
            *pause = 0;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(g_optionsShortcutScreen, struct ScreenMenuFinishTabOptionsTransition *)->mode == -1) {
#else
#line 81
            if (g_optionsShortcutScreen->mode == -1) {
#endif
                humans = 0;
                i = 0;
                player = (u8 *)pause - (((char *)&((Shared_MenuData *)0)->pause - (char *)0) - ((char *)&((Shared_MenuData *)0)->game - (char *)0));
                do {
                    if (((Shared_Game *)player)->playerSettings[i].locked == 0 && ((Shared_Game *)player)->playerSettings[i].enabled == 1) {
                        humans++;
                    }
                    i++;
                } while (i < 4);
                settings = &g_gameSettings;
                if (settings->resolution == 2 && humans >= 2) {
                    Frontend_RequestScreenMode(1);
                } else {
                    Frontend_RequestScreenMode(settings->resolution);
                }
                Tsmos_RequestFrontendShutdown();
                return 0;
            }
            Pools_ResetActorPools((u8 *)pause - (((char *)&((Shared_MenuData *)0)->pause - (char *)0) - ((char *)&((Shared_MenuData *)0)->object - (char *)0)), 0);
            Player_InitializePlayerPool((u8 *)pause - ((char *)&((Shared_MenuData *)0)->pause - (char *)0), 0, 0);
            Scene_LoadLevelResources(&g_world, 0, 0);
            Stage_StartConfiguredMatch();
        }
    }
    return 0;
}
