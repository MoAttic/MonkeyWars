#include "COMMON/TEXTURE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "TYPES.H"
#include "MENU/GFX/RECT.H"
#include "COMMON/RECTANGLE_DRAW.H"
#include "include_asm.h"
#include "abi.h"

extern int g_combineRenderStateEnabled, g_combineCachedCombineMode, g_combineCachedPrimitiveMode, g_combineCachedRenderMode;

extern int g_combineCachedStateWord;
extern GUEST_FIELD(void *) g_combineLoadedPalette;

/* Clip the continuous image extent and its texture interval together, including mirrored draws. */
int Rect_ClipAxis(f32 *start, f32 *end, f32 *u, f32 *v, f32 low, f32 high) {
    if (*start > *end) {
        f32 saved = *start;
        *start = *end;
        *end = saved;
        saved = *u;
        *u = *v;
        *v = saved;
    }
    if (*end <= *start || *end <= low || *start >= high || high <= low)
        return 0;
    const f32 step = (*v - *u) / (*end - *start);
    if (*start < low) {
        *u += step * (low - *start);
        *start = low;
    }
    if (*end > high) {
        *v -= step * (*end - high);
        *end = high;
    }
    return 1;
}

void Rect_DrawRect(f32 x, f32 y, f32 unused, f32 width, f32 height, u32 color) {
    Combine_DrawClippedImageRectangle(x, y, unused, width, height, 0.0f, 0.0f, g_fullImageTextureCoordinate, g_fullImageTextureCoordinate, color);
}

void Rect_DrawGradientRectangle(f32 x, f32 y, s32 unused, f32 z, f32 a4, s32 a5, s32 a6, s32 a7, s32 a8) {
    Combine_DrawClippedGradientQuad(x, y, z, a4, a5, a6, a7, a8);
}

void Rect_ResetRenderState(void) {
    if (g_combineRenderStateEnabled != 0) {
        g_combineRenderStateEnabled = 0;
        g_combineCachedCombineMode = 0;
        g_combineTextureTileMode = 0;
        g_combineCachedPrimitiveMode = 0;
        g_combineCachedRenderMode = 0;
        g_combineTextureRenderMode = 0;
        g_combineCachedStateWord = 0;
        g_combineLoadedPalette = 0;
        g_combineRectangleColor = 0;
        g_combineTexturedRectangleState = 0;
    }
}
