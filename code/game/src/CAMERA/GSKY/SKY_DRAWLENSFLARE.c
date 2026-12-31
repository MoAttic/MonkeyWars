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

/* The smaller of the room found so far and one more bound; an unordered pair takes the bound. */
static float sky_flare_nearer(float room, float bound) {
    return room <= bound ? room : bound;
}

/* An ordinary flare dims as its source leaves the view centre and is gone past the corner. */
static float sky_flare_centre_fade(const SkyFlareInput *in, float distance) {
    const float width_squared = (float)(in->view_width * in->view_width);
    const float height_squared = (float)(in->view_height * in->view_height);
    const float edge = distance / sqrtf(width_squared * 0.25f + height_squared * 0.25f);
    if (edge > 1.0f) {
        return 0.0f;
    }
    return in->intensity * (1.0f - edge);
}

/* A special flare dims over the last half sprite before its source leaves the padded view. */
static float sky_flare_border_fade(const SkyFlareInput *in) {
    const float half = 35.2f;
    float room = (float)in->view_height + half - in->y;
    room = sky_flare_nearer(room, (float)in->view_width + half - in->x);
    room = sky_flare_nearer(room, in->y + half);
    room = sky_flare_nearer(room, in->x + half);
    room = sky_flare_nearer(room, half);
    const float intensity = room < 0.0f ? 0.0f : in->intensity * (room / half);
    if (intensity > 1.0f) {
        return 1.0f;
    }
    if (intensity < 0.0f) {
        return 0.0f;
    }
    return intensity;
}

typedef struct SkyFlareStep {
    float x, y;
} SkyFlareStep;

/* The direction toward the view centre, scaled so its longer axis is one. A source in the middle of the view stacks
 * every sprite there. */
static SkyFlareStep sky_flare_direction(float dx, float dy) {
    if (dx == 0.0f && dy == 0.0f) {
        return (SkyFlareStep){0.0f, 0.0f};
    }
    if (fabsf(dx) > fabsf(dy)) {
        return (SkyFlareStep){dx > 0.0f ? 1.0f : -1.0f, dy / fabsf(dx)};
    }
    return (SkyFlareStep){dx / fabsf(dy), dy > 0.0f ? 1.0f : -1.0f};
}

/* True while a sprite of this half extent still reaches into the view along one axis. */
static bool sky_flare_reaches(float position, float half, float extent) {
    return position > -half && position < extent + half;
}

/* Gives a placed sprite its resource and tint; the first sprite of a special flare is the glow itself. */
static void sky_flare_tint(SkyFlareQuad *q, const SkyFlareInput *in, int sprite, float intensity) {
    if (in->special && sprite == 0) {
        q->resource = 600;
        q->env[0] = q->env[1] = q->env[2] = 255;
        q->env_alpha = intensity * 255.0f;
        return;
    }
    const int32_t *colour = &in->colors[(size_t)sprite * 3U];
    q->resource = 601;
    q->env[0] = colour[0];
    q->env[1] = colour[1];
    q->env[2] = colour[2];
    q->env_alpha = (float)in->alphas[sprite] * intensity;
}

/**
 * Lays out the flare sprites along the line from the source through the view centre.
 * @param in Source position, intensity, view size and the radius, alpha and colour tables.
 * @param out Room for SKY_FLARE_MAX_QUADS quads.
 * @return Quads written, fewer than the maximum when a trailing sprite leaves the view.
 */
static size_t sky_flare_build(const SkyFlareInput *in, SkyFlareQuad out[SKY_FLARE_MAX_QUADS]) {
    float x = in->x, y = in->y;
    /* The centre is a whole pixel. */
    const int32_t centre_x = in->view_width / 2, centre_y = in->view_height / 2;
    const float dx = (float)centre_x - x;
    const float dy = (float)centre_y - y;
    float distance = sqrtf(dx * dx + dy * dy);
    const float intensity = in->special ? sky_flare_border_fade(in) : sky_flare_centre_fade(in, distance);
    const SkyFlareStep step = sky_flare_direction(dx, dy);
    size_t count = 0;
    distance *= 0.4f;
    for (int i = 0; i < SKY_FLARE_MAX_QUADS; i++) {
        x += step.x * distance;
        y += step.y * distance;
        float width = (in->special && i == 0) ? 2.0f : in->radii[i] * 0.03125f;
        width *= 0.55f;
        const float half = width * 16.0f;
        if (!sky_flare_reaches(x, half, (float)in->view_width) || !sky_flare_reaches(y, half, (float)in->view_height)) {
            return count;
        }
        SkyFlareQuad *q = &out[count++];
        q->x = (int16_t)(int32_t)(x - half);
        q->y = (int16_t)(int32_t)(y - half);
        q->size = width;
        sky_flare_tint(q, in, i, intensity);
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
    SkyFlareQuad quads[SKY_FLARE_MAX_QUADS];
    size_t quadCount;
    size_t quadIndex;
    s32 i;
    if (intensity == 0.0f || camera->monochrome) return;
    SkyFlareInput input = {.x = x,
                           .y = y,
                           .intensity = intensity,
                           .special = special,
                           .view_width = g_hudReferenceViewportWidth,
                           .view_height = g_hudReferenceViewportHeight};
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
