#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "TYPES.H"
#include "include_asm.h"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/LENS_FLARE.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "ONSCRN/HUD_DRAW.H"
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include "CAMERA/GSKY/SKY_DRAWLENSFLARE.H"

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
    const int32_t centre_x = vw / 2, centre_y = vh / 2;
    float dx = (float)centre_x - x;
    float dy = (float)centre_y - y;
    float distance = sqrtf(dx * dx + dy * dy);
    float nx, ny, edge, bottom, right, left, top, half, width, alpha;
    size_t count = 0;
    if (!special) {
        edge = distance / sqrtf((float)(vw * vw) * 0.25f + (float)(vh * vh) * 0.25f);
        if (edge > 1.0f) intensity = 0.0f;
        else intensity *= 1.0f - edge;
    }
    distance *= 0.4f;
    if (dx == 0.0f && dy == 0.0f) {
        nx = ny = 0.0f; /* a source in the middle of the view stacks every sprite there */
    } else if (fabsf(dx) > fabsf(dy)) {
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
        if (intensity > 1.0f)
            intensity = 1.0f;
        else if (intensity < 0.0f)
            intensity = 0.0f;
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
            const int32_t *colour = &in->colors[(size_t)i * 3U];
            q->env[0] = colour[0];
            q->env[1] = colour[1];
            q->env[2] = colour[2];
            q->env_alpha = (float)in->alphas[i] * intensity;
        }
    }
    return count;
}

/* 80233920_10.CPP */
/* Clears effect state and initializes its scalar, vector and resource defaults. */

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
    camera->floorSurface = g_defaultCameraSurfaceType;
}

/* 80238670.CPP */
extern s32 g_hudReferenceViewportWidth;
extern void OnScreen_DrawFlareSpriteNative(s32 resourceId, s16 x, s16 y, f32 scaleX, f32 scaleY, const u8 env[4]);
void Sky_DrawLensFlare(const GameplayCamera *camera, f32 x, f32 y, f32 intensity, s32 special, s32 unused) {
    (void)unused;
    FlareRadii radii = k_lensFlareRadii;
    FlareAlphas alphas = k_lensFlareAlphas;
    FlareColors colors = k_lensFlareColors;
    SkyFlareInput input;
    SkyFlareQuad quads[SKY_FLARE_MAX_QUADS];
    size_t quadCount;
    size_t quadIndex;
    s32 i;
    if (intensity == 0.0f || camera->monochrome) return;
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
        /* The middle of the sprite stands on the row of the picture the flare line crosses. */
        const f32 middle = (f32)quad->y + quad->size * 16.0f;
        const s16 y0 = (s16)(quad->y + (s32)lrintf(Hud_SceneRow(middle) - middle));
        OnScreen_DrawFlareSpriteNative(quad->resource, quad->x, y0, quad->size, quad->size, env);
    }
}

extern void Graphu64_ProjectPoint(void *, void *, CVector3 *);

/* Same body as Gsky_ProjectToScreen: project a world point through the view matrix to screen pixels. */
static inline void ProjectToScreen(GameplayCamera *view, CVector3 *point, f32 *screenX, f32 *screenY) {
    CVector3 value;
    f32 half;
    Graphu64_ProjectPoint(view->viewProjection, point, &value);
    const s32 halfWidth = g_hudReferenceViewportWidth / 2;
    const s32 downHalfHeight = -g_hudReferenceViewportHeight / 2;
    const s32 halfHeight = g_hudReferenceViewportHeight / 2;
    half = (f32)halfWidth;
    *screenX = value.x * half + half;
    *screenY = value.y * (f32)downHalfHeight + (f32)halfHeight;
}

/* Draws a lens flare for every particle in the world's draw list that the view sees (flag bit 3 + view index) and whose
 * effect sizes with its opacity, as bright as the particle's alpha (0..255). */
void Gsky_DrawObjectFlares(GameplayCamera *view) {
    Shared_Particle *source;
    f32 x, y;
    const u32 mask = 8U << (u32)view->index;

    for (source = g_world.batchSlotPool.groups.head; source != 0; source = source->groupNext) {
        if (((u32)source->flags & mask) && ((u32)source->desc->flags & (u32)PARTICLE_EFFECT_OPACITY_SIZE)) {
            ProjectToScreen(view, &source->inst.pos, &x, &y);
            Sky_DrawLensFlare(view, x, y, source->alpha * (1.0f / 255.0f), 0, 0);
        }
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
