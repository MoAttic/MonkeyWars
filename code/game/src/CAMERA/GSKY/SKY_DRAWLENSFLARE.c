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
#include <math.h>
#include <stddef.h>
#include <stdint.h>

enum { SKY_FLARE_MAX_QUADS = 7 };

/* The source flare and its trailing sprites are laid out from the source position and the view size. */
typedef struct SkyFlareInput {
    float x, y;
    float intensity;
    int32_t special;
    int32_t view_width;
    int32_t view_height;
    float radii[7];
    int32_t alphas[7];
    int32_t colors[21];
} SkyFlareInput;

/* One flare sprite: where it sits, how large, which sprite resource and the env colour that tints it. */
typedef struct SkyFlareQuad {
    int16_t x, y;
    float size;
    int32_t resource;
    int32_t env[3];
    float env_alpha;
} SkyFlareQuad;

/**
 * Lays out the flare sprites along the line from the source through the view centre.
 * @param in Source position, intensity, view size and the radius, alpha and colour tables.
 * @param out Room for SKY_FLARE_MAX_QUADS quads.
 * @return Quads written, fewer than the maximum when a trailing sprite leaves the view.
 */
static size_t sky_flare_build(const SkyFlareInput *in, SkyFlareQuad out[SKY_FLARE_MAX_QUADS]) {
    float x = in->x, y = in->y, intensity = in->intensity;
    const int32_t special = in->special;
    const int32_t vw = in->view_width, vh = in->view_height;
    float dx = (float)(vw / 2) - x;
    float dy = (float)(vh / 2) - y;
    float distance = sqrtf(dx * dx + dy * dy);
    float nx, ny, edge, bottom, right, left, top, half, width, alpha;
    size_t count = 0;
    if (!special) {
        edge = distance / sqrtf((float)(vw * vw) * 0.25f + (float)(vh * vh) * 0.25f);
        if (edge > 1.0f) intensity = 0.0f;
        else intensity *= 1.0f - edge;
    }
    distance *= 0.4f;
    if ((dx < 0.0f ? -dx : dx) > (dy < 0.0f ? -dy : dy)) {
        nx = dx > 0.0f ? 1.0f : -1.0f;
        ny = dy / (dx < 0.0f ? -dx : dx);
    } else {
        nx = dx / (dy < 0.0f ? -dy : dy);
        ny = dy > 0.0f ? 1.0f : -1.0f;
    }
    if (special) {
        half = 35.2f;
        bottom = (float)vh + half;
        right = (float)vw + half - x;
        left = x + half;
        top = y + half;
        edge = bottom - y;
        if (!(edge <= right)) edge = right;
        if (!(edge <= top)) edge = top;
        if (!(edge <= left)) edge = left;
        if (!(edge <= half)) edge = half;
        if (edge < 0.0f) {
            intensity = 0.0f;
        } else {
            alpha = bottom - y;
            if (!(alpha <= right)) alpha = right;
            if (!(alpha <= top)) alpha = top;
            if (!(alpha <= left)) alpha = left;
            if (!(alpha <= half)) alpha = half;
            intensity *= alpha / half;
        }
        intensity = intensity > 1.0f ? 1.0f : (intensity < 0.0f ? 0.0f : intensity);
    }
    for (int i = 0; i < 7; i++) {
        SkyFlareQuad *q;
        x += nx * distance;
        y += ny * distance;
        width = (special && i == 0) ? 2.0f : in->radii[i] * 0.03125f;
        width *= 0.55f;
        half = width * 16.0f;
        if (!(x > -half && x < (float)vw + half && y > -half && y < (float)vh + half)) {
            return count;
        }
        q = &out[count++];
        q->x = (int16_t)(int32_t)(x - half);
        q->y = (int16_t)(int32_t)(y - half);
        q->size = width;
        if (special && i == 0) {
            q->resource = 600;
            q->env[0] = q->env[1] = q->env[2] = 255;
            q->env_alpha = intensity * 255.0f;
        } else {
            q->resource = 601;
            q->env[0] = in->colors[i * 3];
            q->env[1] = in->colors[i * 3 + 1];
            q->env[2] = in->colors[i * 3 + 2];
            q->env_alpha = (float)in->alphas[i] * intensity;
        }
    }
    return count;
}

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
    SkyFlareInput input;
    SkyFlareQuad quads[SKY_FLARE_MAX_QUADS];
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
    quadCount = sky_flare_build(&input, quads);
    for (quadIndex = 0; quadIndex < quadCount; quadIndex++) {
        const SkyFlareQuad *quad = &quads[quadIndex];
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
