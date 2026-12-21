#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "TYPES.H"
#include "include_asm.h"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include <stdlib.h>
#include "COMMON/DESCRIPTORRECAT29.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/LENS_FLARE.H"
#include "renderer/r_sky_data.h"

/* 80233920_10.CPP */
/* Clears effect state and initializes its scalar, vector and resource defaults. */

extern unsigned char g_defaultCameraSurfaceType[];
#define g_defaultCameraSurfaceType STORAGE_VIEW(g_defaultCameraSurfaceType, s32 [])
void Sky_InitializeLensFlareState(GameplayCamera *camera) {
    camera->bobSuppressed = 1;
    camera->lensFlareInputOne = camera->lensFlareInputTwo = 0;
    camera->lensFlareInputThree = camera->lensFlareInputFour = 0;
    camera->floorSampleX = camera->floorSampleY = camera->floorSampleZ = 0;
    camera->floorHeightOffset = 0;
    camera->floorSampleData = (Shared_Quad){.f = {0, 0, 0, 1}};
    camera->floorPoly = 0;
    camera->zoomBlend = 0;
    camera->zoomFov = 0.174532949924469f;
    camera->floorSurface = *g_defaultCameraSurfaceType;
}

/* 80238670.CPP */
typedef struct ClipView FlareActor;
extern s32 g_hudReferenceViewportWidth;
extern f32 Gu_Sqrtf(f32);
extern s32 OnScreen_DrawFlareSpriteNative(s32 resourceId, s16 x, s16 y, f32 scaleX, f32 scaleY, const u8 env[4]);
void Sky_DrawLensFlare(FlareActor *actor, f32 x, f32 y, f32 intensity, s32 special, s32 unused) {
    FlareRadii radii = k_lensFlareRadii;
    FlareAlphas alphas = k_lensFlareAlphas;
    FlareColors colors = k_lensFlareColors;
    R_SkyFlareInput input;
    R_SkyFlareQuad quads[R_SKY_FLARE_MAX_QUADS];
    size_t quadCount;
    size_t quadIndex;
    s32 i;
    if (intensity == 0.0f || actor->hidden) return;
    input.x = x;
    input.y = y;
    input.intensity = intensity;
    input.special = special;
    input.view_width = g_hudReferenceViewportWidth;
    input.view_height = g_hudReferenceViewportHeight;
    for (i = 0; i < 7; i++) {
        input.radii[i] = radii.value[i];
        input.alphas[i] = alphas.value[i];
    }
    for (i = 0; i < 21; i++) {
        input.colors[i] = colors.value[i];
    }
    quadCount = R_SkyFlareBuild(&input, quads);
    for (quadIndex = 0; quadIndex < quadCount; quadIndex++) {
        const R_SkyFlareQuad *quad = &quads[quadIndex];
        const u8 env[4] = {(u8)quad->env[0], (u8)quad->env[1], (u8)quad->env[2], (u8)(u32)quad->env_alpha};
        if (!OnScreen_DrawFlareSpriteNative(quad->resource, quad->x, quad->y, quad->size, quad->size, env))
            abort();
    }
}

/* An object that shines a lens flare: its world position, the views that see it (bit 3 + view index),
 * a pointer to its state flags (0x80000 = flare lit) and the flare brightness (0..255). Unit-private view. */
typedef struct FlareSource FlareSource;
struct FlareSource {
    char pad0[0x8];
    CVector3 position;
    char pad14[0x5C - 0x14];
    s32 viewMask;
    char pad60[0x118 - 0x60];
    void *state;
    char pad11C[0x198 - 0x11C];
    f32 brightness;
    char pad19C[0x1F4 - 0x19C];
    void *next;
};
typedef struct FlareSourceList { void *first; } FlareSourceList;
extern FlareSourceList g_lensFlareSources;
extern void Graphu64_ProjectPoint(void *, void *, CVector3 *);

/* Same body as Gsky_ProjectToScreen: project a world point through the view matrix to screen pixels. */
static inline void ProjectToScreen(FlareActor *view, CVector3 *point, f32 *screenX, f32 *screenY) {
    CVector3 value;
    f32 half;
    Graphu64_ProjectPoint(view->viewProjection, point, &value);
    half = (f32)(g_hudReferenceViewportWidth / 2);
    *screenX = value.x * half + half;
    *screenY = value.y * (f32)(-g_hudReferenceViewportHeight / 2) + (f32)(g_hudReferenceViewportHeight / 2);
}

/* Draws the lens flares of every lit flare source the view can see. */
void Gsky_DrawObjectFlares(FlareActor *view) {
    FlareSource *source;
    f32 x, y;
    s32 mask = 8 << view->index;

    for (source = ((FlareSource *)(g_lensFlareSources.first)); source != 0; source = ((FlareSource *)(source->next))) {
        if ((source->viewMask & mask) && (*((s32 *)(source->state)) & 0x80000)) {
            ProjectToScreen(view, &source->position, &x, &y);
            Sky_DrawLensFlare(view, x, y, source->brightness * (1.0f / 255.0f), 0, 0);
        }
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
