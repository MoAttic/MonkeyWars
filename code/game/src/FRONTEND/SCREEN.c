#include "include_asm.h"
#include "PORT/GAME_FAIL.H"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OSVISCALE.H"
#include "COMMON/NODERECAT2A8.H"
#include "TYPES.H"
#include "stddef.h"
#include "COMMON/BOOT_TV_TYPE.H"
#include "FRONTEND/SCREEN.H"
#include "acmd.h"
#include "TYPES.H"
#include "FRONTEND/SCREEN_VIDEO_MODE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/GAME_SESSION.H"

/* 8040B45C_21.CPP */
/* Selects the video mode and applies framebuffer and display configuration; the mode-to-word-array cast preserves configuration-store and mode-load scheduling. */
u32 Defs_GetMemorySize(void); /* extern */
                                 /* extern */
void Frontend_SetVideoModeAndViewports(unsigned, int, int, int, int, int);
extern s32 g_frontendVideoModeVariantBit;
extern s32 g_hudReferenceViewportWidth;
extern s32 g_frontendCurrentVideoModeIndex;
extern FrontendVideoDimensions g_frontendRegionVideoModes[2][5];
extern struct FrontendVideoModeParameters g_frontendDefaultVideoModes[];
extern RecGobjinstSampleBoneTranslation g_frontendVideoModeRenderConfigs[];
/** Video modes with a render configuration: the index a screen mode may take. */
enum { SCREEN_MODE_COUNT = 3 };

/** The largest width or height a viewport takes, which keeps the fixed point scales inside 32 bits. */
enum { SCREEN_VIEWPORT_MAX = 65536 };

static inline void set_config(const RecGobjinstSampleBoneTranslation *config) {
    g_frontendViDitherFilterEnabled = config->x;
    g_geometryAntialiasingEnabled = config->y;
    g_frontendVideoModeVariantBit = config->z;
    g_geometryTextureFilterOverride = config->pad0;
    g_geometryTexturePerspectiveOverride = config->pad1;
}

static inline void set_mode(const struct FrontendVideoModeParameters *mode) {
    g_hudReferenceViewportWidth = mode->width;
    g_hudReferenceViewportHeight = mode->viewportHeight;
    Frontend_SetVideoModeAndViewports((unsigned)mode->width, mode->viewportHeight, mode->offsetX, mode->offsetY, mode->borderX,
                                      mode->borderY);
}

/** Puts the screen mode the index names on screen, and picks the index by memory size when none is chosen yet. */
void Frontend_ApplyVideoMode(void) {
    const struct FrontendVideoModeParameters *videoMode;

    g_gameSession.players->word38 = 2;
    if (g_frontendCurrentVideoModeIndex == -1) {
        g_frontendCurrentVideoModeIndex = Defs_GetMemorySize() != 0x400000 ? 1 : 0;
        g_gameSettings.resolution = (u8)g_frontendCurrentVideoModeIndex;
    }
    if (g_frontendCurrentVideoModeIndex < 0 || g_frontendCurrentVideoModeIndex >= SCREEN_MODE_COUNT) {
        G_Fatal("screen: no video mode %d", (int)g_frontendCurrentVideoModeIndex);
    }
#if CONSOLE_TV_TYPE == 1
    videoMode = &((const struct FrontendVideoModeParameters *)g_frontendRegionVideoModes)[g_frontendCurrentVideoModeIndex];
#else
    videoMode = &g_frontendDefaultVideoModes[g_frontendCurrentVideoModeIndex];
#endif
    set_config(&g_frontendVideoModeRenderConfigs[g_frontendCurrentVideoModeIndex]);
    set_mode(videoMode);
}

extern unsigned short g_frontendVideoModeId;
extern Modep g_frontendVideoMode;
extern Modep g_videoModeLabels[];

/* VI start registers (hStart, vStart) hold the first pixel/line in the high half and the last in the low half. */
/* Resizes the selected VI mode (table g_videoModeLabels[g_frontendVideoModeId], copied to g_frontendVideoMode) to width x height around its
 * horizontal and field centres moved by (x, y), shrinks the active area by the borders, rescales X and Y, clamps the
 * last pixel and lines to the original mode and applies it. */
void Frontend_SetVideoViewport(s32 width, s32 height, s32 x, s32 y, s32 borderX, s32 borderY) {
    u16 vFirst[2], vLast[2], vLastOriginal[2];
    u16 centerY[2];
    Modep *mode = &g_frontendVideoMode;
    u16 hFirst, hLast, hLastOriginal;
    u32 scaleY;
    s32 centerX, scaleX;

    /* A viewport past these limits would overflow the centre and scale arithmetic below, and an empty one divides by zero. */
    if (width < 1 || height < 1 || width > SCREEN_VIEWPORT_MAX || height > SCREEN_VIEWPORT_MAX || x < -SCREEN_VIEWPORT_MAX ||
        x > SCREEN_VIEWPORT_MAX || y < -SCREEN_VIEWPORT_MAX || y > SCREEN_VIEWPORT_MAX || borderX < 0 ||
        borderX > SCREEN_VIEWPORT_MAX || borderY < 0 || borderY > SCREEN_VIEWPORT_MAX) {
        return;
    }
    *mode = g_videoModeLabels[(s16)g_frontendVideoModeId];
    hFirst = (u16)(mode->comRegs.hStart >> 16u);
    hLast = (u16)mode->comRegs.hStart;
    vFirst[0] = (u16)(mode->fldRegs[0].vStart >> 16u);
    vLast[0] = (u16)mode->fldRegs[0].vStart;
    hLastOriginal = hLast;
    centerX = ((s16)hLast - (s16)hFirst) / 2 + (s16)hFirst - x;
    centerY[0] = vFirst[0] + ((s16)vLast[0] - (s16)vFirst[0]) / 2;
    scaleY = mode->fldRegs[0].yScale;
    hFirst = centerX - width / 2 + borderX / 2;
    hLast = centerX + width / 2 - borderX * 2;
    vFirst[1] = (u16)(mode->fldRegs[1].vStart >> 16u);
    vLast[1] = (u16)mode->fldRegs[1].vStart;
    centerY[1] = vFirst[1] + ((s16)vLast[1] - (s16)vFirst[1]) / 2;
    centerY[0] -= y;
    vFirst[0] = centerY[0] - height / 2 + borderY / 2;
    vLast[0] = centerY[0] + height / 2 - borderY * 2;
    const s32 spanY = (s16)vLast[0] - (s16)vFirst[0];
    const s32 spanX = (s16)hLast - (s16)hFirst;
    if (spanY <= 0 || spanX <= 0) {
        return; /* too small to scale: the mode of the table stays */
    }
    scaleY &= 0xFFFF0000u;
    scaleY |= (u32)(height * 2048 / spanY) & 0xFFFFu;
    vLastOriginal[0] = (u16)mode->fldRegs[0].vStart;
    centerY[1] -= y;
    vFirst[1] = centerY[1] - height / 2 + borderY / 2;
    vLast[0] -= 3;
    vLast[1] = centerY[1] + height / 2 - borderY * 2;
    vLastOriginal[1] = (u16)mode->fldRegs[1].vStart;
    vLast[1] -= 3;
    scaleX = width * 1024 / spanX;
    if ((s16)vLastOriginal[0] < (s16)vLast[0]) vLast[0] = vLastOriginal[0];
    if ((s16)vLastOriginal[1] < (s16)vLast[1]) vLast[1] = vLastOriginal[1];
    if ((s16)hLastOriginal < (s16)hLast) hLast = hLastOriginal;
    mode->fldRegs[0].yScale = scaleY;
    mode->fldRegs[1].yScale = scaleY;
    mode->fldRegs[0].origin = 0;
    mode->fldRegs[1].origin = width * 2;
    mode->comRegs.width = width;
    mode->comRegs.xScale = scaleX;
    mode->comRegs.hStart = ((u32)hFirst << 16u) | (u32)hLast;
    mode->fldRegs[0].vStart = ((u32)vFirst[0] << 16u) | (u32)vLast[0];
    mode->fldRegs[1].vStart = ((u32)vFirst[1] << 16u) | (u32)vLast[1];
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
        if (Defs_GetMemorySize() != 0x400000) {
            g_frontendCurrentVideoModeIndex = 1;
        } else {
            g_frontendCurrentVideoModeIndex = 0;
        }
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
/* Selects the video mode and resets viewport dimensions on the linked views. */
extern int g_frontendVideoModeVariantBit;
extern unsigned int VideoModeIds[3][8];

void Frontend_SetVideoModeAndViewports(unsigned width, int viewportHeight, int offsetX, int offsetY, int borderX, int borderY) {
    unsigned flags = 0;
#if CONSOLE_TV_TYPE == 0
    const int region = 1;
#else
    const int region = 0;
#endif
    GameplayCamera *node;

    /* A mode is wide when its width passes the 4:3 width of the view height it is laid for. */
    const bool wide = width > (unsigned)g_hudReferenceViewportHeight * 4u / 3u;
    if (wide) {
        flags |= 4u | 1u;
    }
    if (g_frontendVideoModeVariantBit) {
        flags |= 2u;
    }
    g_frontendVideoModeId = VideoModeIds[region][flags];
    Frontend_SetVideoViewport((s32)width, viewportHeight, offsetX, offsetY, borderX, borderY);
    node = g_gameSession.players->active.head;
    while (node) {
        node->viewLeft = 0.0f;
        node->viewTop = 0.0f;
        node->viewWidth = (f32)g_hudReferenceViewportWidth;
        node->viewHeight = (f32)g_hudReferenceViewportHeight;
        node = (GameplayCamera *)node->next;
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
