#include "include_asm.h"
#include "PORT/GAME_FAIL.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/NODERECAT2A8.H"
#include "TYPES.H"
#include "stddef.h"
#include "CINEMA/CINEMA.H"
#include "FRONTEND/SCREEN.H"
#include "acmd.h"
#include "TYPES.H"
#include "FRONTEND/SCREEN_VIDEO_MODE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"

/* 8040B45C_21.CPP */
/* Selects the screen mode: its render configuration and its viewport size. */
extern s32 g_hudReferenceViewportWidth;
extern s32 g_frontendCurrentVideoModeIndex;
extern FrontendVideoDimensions g_frontendRegionVideoModes[2][5];
extern RecGobjinstSampleBoneTranslation g_frontendVideoModeRenderConfigs[];
/** Video modes with a render configuration: the index a screen mode may take. */
enum { SCREEN_MODE_COUNT = 3 };

static inline void set_config(const RecGobjinstSampleBoneTranslation *config) {
    g_frontendViDitherFilterEnabled = config->x;
    g_geometryAntialiasingEnabled = config->y;
    g_geometryTextureFilterOverride = config->pad0;
    g_geometryTexturePerspectiveOverride = config->pad1;
}

/** Takes the size as the HUD reference and gives every linked view that size. The viewport of a camera sequence keeps its share of it. */
static inline void set_viewports(const FrontendVideoDimensions *size) {
    const s32 fromWidth = g_hudReferenceViewportWidth;
    const s32 fromHeight = g_hudReferenceViewportHeight;
    g_hudReferenceViewportWidth = size->width;
    g_hudReferenceViewportHeight = size->height;
    for (GameplayCamera *node = g_gameSession.players->active.head; node; node = (GameplayCamera *)node->next) {
        node->viewLeft = 0.0f;
        node->viewTop = 0.0f;
        node->viewWidth = (f32)g_hudReferenceViewportWidth;
        node->viewHeight = (f32)g_hudReferenceViewportHeight;
    }
    Cinema_ReferenceScreenChanged(fromWidth, fromHeight);
}

/** Puts the screen mode the index names on screen, and picks the high resolution one when none is chosen yet. */
void Frontend_ApplyVideoMode(void) {
    g_gameSession.players->word38 = 2;
    if (g_frontendCurrentVideoModeIndex == -1) {
        g_frontendCurrentVideoModeIndex = 1;
        g_gameSettings.resolution = (u8)g_frontendCurrentVideoModeIndex;
    }
    if (g_frontendCurrentVideoModeIndex < 0 || g_frontendCurrentVideoModeIndex >= SCREEN_MODE_COUNT) {
        G_Fatal("screen: no video mode %d", (int)g_frontendCurrentVideoModeIndex);
    }
    set_config(&g_frontendVideoModeRenderConfigs[g_frontendCurrentVideoModeIndex]);
    set_viewports(&g_frontendRegionVideoModes[0][g_frontendCurrentVideoModeIndex]);
}

extern int g_frontendActiveVideoModeIndex;
extern int g_frontendKeepCurrentVideoModeOnce;
/* Stores its argument in g_frontendCurrentVideoModeIndex, which Frontend_GetCurrentVideoModeIndex_de returns, and calls Frontend_ApplyVideoMode. */
void Frontend_ApplyScreenModeValue(s32 value) {
    g_frontendCurrentVideoModeIndex = value;
    Frontend_ApplyVideoMode();
}
/* Gives g_selectionMessageStage the value 0x14 when it is still zero. */
extern s32 g_selectionMessageStage;
void Frontend_StartScreenModeFade(void) {
    if (g_selectionMessageStage == 0) {
        g_selectionMessageStage = 20;
    }
}
/* Detects the storage configuration and updates the cached selection. */
 /* extern */
                                  /* extern */
void Frontend_UpdateScreenMode(void) {
    if (g_frontendCurrentVideoModeIndex == -1) {
        g_frontendCurrentVideoModeIndex = 1;
        g_gameSettings.resolution = (u8)g_frontendCurrentVideoModeIndex;
    }
    if ((g_selectionMessageStage < 5) && (g_frontendActiveVideoModeIndex != g_frontendCurrentVideoModeIndex)) {
        Frontend_ApplyVideoMode();
        g_frontendActiveVideoModeIndex = g_frontendCurrentVideoModeIndex;
    }
}
/* Requests a new value when no change is pending: if g_selectionMessageStage is zero and the value differs from
   g_frontendCurrentVideoModeIndex, remembers the old value in g_frontendActiveVideoModeIndex, stores the new one, sets g_frontendKeepCurrentVideoModeOnce and starts
   the 0x14-tick countdown g_selectionMessageStage. */
void Frontend_RequestScreenMode(s32 value) {
    if (g_selectionMessageStage == 0 && value != g_frontendCurrentVideoModeIndex) {
        g_frontendKeepCurrentVideoModeOnce = 1;
        g_frontendActiveVideoModeIndex = g_frontendCurrentVideoModeIndex;
        g_frontendCurrentVideoModeIndex = value;
        g_selectionMessageStage = 20;
    }
}
/* Returns the word held in g_frontendCurrentVideoModeIndex. */
s32 Frontend_GetScreenMode(void) {
    return g_frontendCurrentVideoModeIndex;
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
