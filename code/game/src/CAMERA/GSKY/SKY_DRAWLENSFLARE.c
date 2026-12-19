#include "PORT/STORAGE_VIEW.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VIEWFLAGS.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "TYPES.H"
#include "include_asm.h"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/GFX.H"
#include "gbi.h"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "GFX/TEXT/ONSCREEN_DRAWSCALEDMASKEDTILEGRID.H"
#include "COMMON/LENS_FLARE.H"
#include "render/native_sky_data.h"

/* 80233920_10.CPP */
/* Clears effect state and initializes its scalar, vector and resource defaults. */

extern unsigned char g_defaultCameraSurfaceType[];
#define g_defaultCameraSurfaceType STORAGE_VIEW(g_defaultCameraSurfaceType, s32 [])
void Sky_InitializeLensFlareState(LensFlareEffectState *effectState) {
    f32 zeroValue;
    CVector3 *vectorDefaults;

    effectState->initialScalar.i = 0;
    zeroValue = effectState->initialScalar.f;
    effectState->enabled = 1;
    vectorDefaults = &effectState->v;
    effectState->stateWordOne = 0;
    effectState->stateWordTwo = 0;
    effectState->stateWordThree = 0;
    effectState->stateWordFour = 0;
    effectState->stateWordFive = 0;
    effectState->stateWordSix = 0;
    effectState->stateWordSeven = 0;
    vectorDefaults->z = zeroValue;
    vectorDefaults->y = zeroValue;
    effectState->v.x = zeroValue;
    effectState->scale = 1.0f;
    effectState->stateWordEight = 0;
    effectState->scalarOffset = zeroValue;
    effectState->defaultAngle = 0.174532949924469f;
    effectState->defaultStateValue = (s32) *g_defaultCameraSurfaceType;
}

/* 80238670.CPP */
typedef struct ClipView FlareActor;
extern s32 g_hudReferenceViewportWidth;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 45
extern Gfx *g_displayListCursor;
#endif
extern f32 Gu_Sqrtf(f32);
#if __SIZEOF_POINTER__ > 4
extern s32 OnScreen_DrawFlareSpriteNative(s32 resourceId, s16 x, s16 y, f32 scaleX, f32 scaleY, const u8 env[4]);
#endif
void Sky_DrawLensFlare(FlareActor *actor, f32 x, f32 y, f32 intensity, s32 special, s32 unused) {
    FlareRadii radii = k_lensFlareRadii;
    FlareAlphas alphas = k_lensFlareAlphas;
    FlareColors colors = k_lensFlareColors;
    N64cSkyFlareInput input;
    N64cSkyFlareQuad quads[N64C_SKY_FLARE_MAX_QUADS];
    size_t quadCount;
    size_t quadIndex;
    Gfx *gfx;
    s32 i;
    if (intensity == 0.0f || actor->hidden) return;
#if __SIZEOF_POINTER__ > 4
    gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 58
    gfx = g_displayListCursor++;
#endif
    gDPSetTextureFilter(gfx, G_TF_BILERP);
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
    quadCount = n64c_sky_flare_build(&input, quads);
#if __SIZEOF_POINTER__ > 4
    /* r_nativeWorld 1 or 2 gives the flare combiner a defined prim colour (black) in place of whatever the last particle
     * left in the list, so the native sprites and the guest's draw the same colour: env times texel. */
    if (n64c_native_world_mode != 0 && n64c_sky_flare_native_tile && quadCount != 0) {
        gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 0, 0, 0);
    }
#endif
    for (quadIndex = 0; quadIndex < quadCount; quadIndex++) {
#if __SIZEOF_POINTER__ > 4
        if (n64c_native_world_mode != 0 && n64c_sky_flare_native_tile) {
            u8 env[4];
            env[0] = (u8)quads[quadIndex].env[0];
            env[1] = (u8)quads[quadIndex].env[1];
            env[2] = (u8)quads[quadIndex].env[2];
            env[3] = (u8)(u32)quads[quadIndex].env_alpha;
            gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), quads[quadIndex].env[0], quads[quadIndex].env[1], quads[quadIndex].env[2], quads[quadIndex].env_alpha);
            if (n64c_native_world_mode == 2 &&
                OnScreen_DrawFlareSpriteNative(quads[quadIndex].resource, quads[quadIndex].x, quads[quadIndex].y, quads[quadIndex].size, quads[quadIndex].size, env))
                continue;
            if (n64c_native_world_mode == 1) {
                OnScreen_DrawSpriteResource(quads[quadIndex].resource, 0, quads[quadIndex].x, quads[quadIndex].y, quads[quadIndex].size, quads[quadIndex].size, 1);
                OnScreen_DrawFlareSpriteNative(quads[quadIndex].resource, quads[quadIndex].x, quads[quadIndex].y, quads[quadIndex].size, quads[quadIndex].size, env);
                continue;
            }
            OnScreen_DrawSpriteResource(quads[quadIndex].resource, 0, quads[quadIndex].x, quads[quadIndex].y, quads[quadIndex].size, quads[quadIndex].size, 1);
            continue;
        }
        gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), quads[quadIndex].env[0], quads[quadIndex].env[1], quads[quadIndex].env[2], quads[quadIndex].env_alpha);
#else
#line 107
        gDPSetEnvColor(g_displayListCursor++, quads[quadIndex].env[0], quads[quadIndex].env[1], quads[quadIndex].env[2], quads[quadIndex].env_alpha);
#endif
        OnScreen_DrawSpriteResource(quads[quadIndex].resource, 0, quads[quadIndex].x, quads[quadIndex].y, quads[quadIndex].size, quads[quadIndex].size, 1);
    }
}

/* An object that shines a lens flare: its world position, the views that see it (bit 3 + view index),
 * a pointer to its state flags (0x80000 = flare lit) and the flare brightness (0..255). Unit-private view. */
typedef struct FlareSource FlareSource;
#if __SIZEOF_POINTER__ > 4
struct FlareSource {
    char pad0[0x8];
    CVector3 position;
    char pad14[0x5C - 0x14];
    s32 viewMask;
    char pad60[0x118 - 0x60];
    N64cGuestPtr state;
    char pad11C[0x198 - 0x11C];
    f32 brightness;
    char pad19C[0x1F4 - 0x19C];
    N64cGuestPtr next;
};
#else
#line 119
struct FlareSource {
    char pad0[0x8];
    CVector3 position;
    char pad14[0x5C - 0x14];
    s32 viewMask;
    char pad60[0x118 - 0x60];
    s32 *state;
    char pad11C[0x198 - 0x11C];
    f32 brightness;
    char pad19C[0x1F4 - 0x19C];
    FlareSource *next;
};
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct FlareSourceList { N64cGuestPtr first; } FlareSourceList;
#else
#line 131
typedef struct FlareSourceList { FlareSource *first; } FlareSourceList;
#endif
extern FlareSourceList g_lensFlareSources;
extern void Onscrn_SetupSpriteMode(s32);
extern s32 Geometry_SetModePreset(s32);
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
#if __SIZEOF_POINTER__ <= 4
#line 148
    Gfx **gfx = &g_displayListCursor;
#endif
    Gfx *g;
    FlareSource *source;
    f32 x, y;
    s32 mask = 8 << view->index;

    Onscrn_SetupSpriteMode(100);
    Geometry_SetModePreset(26);
#if __SIZEOF_POINTER__ > 4
    g = GUEST_GET(g_displayListCursor, Gfx *);
    gDPSetTextureFilter(g++, G_TF_BILERP);
    GUEST_SET(g_displayListCursor, g);
#else
#line 156
    g = *gfx;
    gDPSetTextureFilter(g++, G_TF_BILERP);
    *gfx = g;
#endif
#if __SIZEOF_POINTER__ > 4
    for (source = GUEST_GET(g_lensFlareSources.first, FlareSource *); source != 0; source = GUEST_GET(source->next, FlareSource *)) {
#else
#line 160
    for (source = g_lensFlareSources.first; source != 0; source = source->next) {
#endif
#if __SIZEOF_POINTER__ > 4
        if ((source->viewMask & mask) && (*GUEST_GET(source->state, s32 *) & 0x80000)) {
#else
#line 161
        if ((source->viewMask & mask) && (*source->state & 0x80000)) {
#endif
            ProjectToScreen(view, &source->position, &x, &y);
            Sky_DrawLensFlare(view, x, y, source->brightness * (1.0f / 255.0f), 0, 0);
        }
    }
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_CAMERA_GSKY_SKY_DRAWLENSFLARE_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_CAMERA_GSKY_SKY_DRAWLENSFLARE_C.H"
#endif
#endif
/* end of guest layout checks */
