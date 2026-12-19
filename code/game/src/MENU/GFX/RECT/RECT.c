#include "COMMON/TEXTURE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "gbi.h"
#include "COMMON/GFX.H"
#include "TYPES.H"
#include "MENU/GFX/RECT.H"
#include "COMMON/RECTANGLE_DRAW.H"
#include "include_asm.h"
#include "abi.h"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 11
extern Gfx *g_displayListCursor;
#endif

extern void Combine_SetRenderMode(s32 mode);

extern void Combine_SetCombineMode(s32 mode);

extern void Combine_SetPrimitiveVertexMode(s32 mode);

static inline void sync(void) {
    Gfx *cmd;

    if (g_combinePipelineSyncPending == 0) {
        g_combinePipelineSyncPending = 1;
#if __SIZEOF_POINTER__ > 4
        cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 24
        cmd = g_displayListCursor++;
#endif
        gDPPipeSync(cmd);
    }
}

static inline void emit(unsigned int w0, unsigned int w1) {
    Gfx *cmd;

#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 32
    cmd = g_displayListCursor++;
#endif
    _GBI_CMD(cmd, w0, w1);
}

extern int g_combineRenderStateEnabled, g_combineCachedCombineMode, g_combineCachedPrimitiveMode, g_combineCachedRenderMode;

extern int g_combineCachedStateWord;
extern GUEST_FIELD(void *) g_combineLoadedPalette;

static inline void beginFrame(void) {
    Gfx *g;

    g_combinePipelineSyncPending = 1;
#if __SIZEOF_POINTER__ > 4
    g = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 44
    g = g_displayListCursor++;
#endif
    gDPPipeSync(g);
}

void Rect_DrawRect(f32 x, f32 y, f32 unused, f32 width, f32 height, u32 color) {
    Combine_DrawClippedImageRectangle(x, y, unused, width, height, 0.0f, 0.0f, g_fullImageTextureCoordinate, g_fullImageTextureCoordinate, color);
}

void Rect_DrawGradientRectangle(f32 x, f32 y, s32 unused, f32 z, f32 a4, s32 a5, s32 a6, s32 a7, s32 a8) {
    g_combineTexturedRectangleState = 0;
    g_combinePipelineSyncPending = 0;
#if __SIZEOF_POINTER__ > 4
    if (Combine_DrawGradientQuadNative(x, y, z, a4, (u32)a5, (u32)a6, (u32)a7, (u32)a8)) {
        return;
    }
#endif
    Combine_SetRenderMode(12);
    Combine_SetCombineMode(5);
    if (g_combineTextureTileMode != 7) {
        g_combineTextureTileMode = 7;
        sync();
        emit(0xE3000C00, 0);
    }
    if (g_combineTextureRenderMode != 14) {
        g_combineTextureRenderMode = 14;
        sync();
        emit(0xD7000000, 0x80008000);
    }
    if (g_combineRenderSwitches.x == 0) {
        Combine_SetPrimitiveVertexMode(9);
        Combine_DrawClippedGradientQuad(x, y, z, a4, a5, a6, a7, a8);
    }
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

void Rect_SetTexturePerspectiveMode(s32 mode) {
    if (mode != g_combineTextureTileMode) {
        g_combineTextureTileMode = mode;
        if (g_combinePipelineSyncPending == 0) {
            beginFrame();
        }
        switch (mode) {
        case 6: {
#if __SIZEOF_POINTER__ > 4
            Gfx *g = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 96
            Gfx *g = g_displayListCursor++;
#endif
            gDPSetTexturePersp(g, G_TP_PERSP);
            break;
        }
        case 7: {
#if __SIZEOF_POINTER__ > 4
            Gfx *g = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 101
            Gfx *g = g_displayListCursor++;
#endif
            gDPSetTexturePersp(g, G_TP_NONE);
            break;
        }
        }
    }
}

/* Switches the texture mode (forced to 14 while g_combineTexturingEnabled is clear), emitting a full-sync command the first time and a texture-enable command for modes 13 and 14. */

/* Sets the environment and primitive colours from a packed 0xAARRGGBB colour when it differs from
   the last one set, g_combineRectangleColor: appends 0xFB (environment, alpha zero) and 0xFA (primitive, with
   alpha) commands to the display list g_displayListCursor_SimpleDrawcachedmodel points into. */

void Rect_SetTextureMode(s32 mode) {
    if (g_combineRenderSwitches.z == 0) {
        mode = 14;
    }
    if (mode != g_combineTextureRenderMode) {
        g_combineTextureRenderMode = mode;
        if (g_combinePipelineSyncPending == 0) {
            beginFrame();
        }
#if __SIZEOF_POINTER__ > 4
        if (mode == 13) gSPTexture(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 32768, 32768, 0, 0, G_ON) else if (mode == 14) gSPTexture(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 32768, 32768, 0, 0, G_OFF);
#else
#line 124
        if (mode == 13) gSPTexture(g_displayListCursor++, 32768, 32768, 0, 0, G_ON) else if (mode == 14) gSPTexture(g_displayListCursor++, 32768, 32768, 0, 0, G_OFF);
#endif
    }
}

void Rect_SyncPipeline(void) {
    Gfx *gfx;

    if (g_combinePipelineSyncPending == 0) {
        g_combinePipelineSyncPending = 1;
#if __SIZEOF_POINTER__ > 4
        gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 133
        gDPPipeSync(g_displayListCursor++);
#endif
    }
}

void Rect_ResetPipelineSync(void) {
    g_combinePipelineSyncPending = 0;
}

void Rect_SetPackedColor(u32 color) {
    Gfx *gfx;

    if (color == g_combineRectangleColor) {
        return;
    }
    g_combineRectangleColor = color;
#if __SIZEOF_POINTER__ > 4
    gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 148
    gfx = g_displayListCursor++;
#endif
    gDPSetEnvColor(gfx, color >> 16, (color & 0xFF00) >> 8, color, 0);
#if __SIZEOF_POINTER__ > 4
    gfx = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 150
    gfx = g_displayListCursor++;
#endif

    gDPSetPrimColor(gfx, 0, 0, color >> 16, (color & 0xFF00) >> 8, color, color >> 24);
}

/* A screen coordinate in the 10.2 fixed point of a texture rectangle edge, rounded to the nearest quarter pixel. The
 * emitter clips the rectangle to the screen's left and top edges first, so the value is never negative. */
static inline s32 rect_u10_2_round(f32 value) {
    return (s32)(value * 4.0f + 0.5f);
}

void Rect_EmitTextureRectF(f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1) {
    f32 scaleU;
    f32 scaleV;
    f32 spanX;
    f32 spanY;
    s32 xl;
    s32 yl;
    s32 xh;
    s32 yh;
    s32 dsdx;
    s32 dtdy;
    s32 startS;
    s32 startT;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_combineBoundImage, Texture *)->width == 0 || GUEST_GET(g_combineBoundImage, Texture *)->height == 0) {
#else
#line 177
    if (g_combineBoundImage->width == 0 || g_combineBoundImage->height == 0) {
#endif
        return;
    }
    spanX = x1 - x0;
    spanY = y1 - y0;
    if (spanX <= 0.0f || spanY <= 0.0f) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    scaleU = (f32)(GUEST_GET(g_combineBoundImage, Texture *)->width << 10);
#else
#line 192
    scaleU = (f32)(g_combineBoundImage->width << 10);
#endif
    dsdx = (s32)(((u1 - u0) * scaleU) / spanX);
#if __SIZEOF_POINTER__ > 4
    scaleV = (f32)(GUEST_GET(g_combineBoundImage, Texture *)->height << 10);
#else
#line 194
    scaleV = (f32)(g_combineBoundImage->height << 10);
#endif
    dtdy = (s32)(((v1 - v0) * scaleV) / spanY);
    /* A texture rectangle's edges are unsigned. A part left of or above the screen is clipped off: the visible part
     * starts at the screen edge, its texture start moves by the same share of the span, and the step stays the
     * whole rectangle's. */
    if (x0 < 0.0f) {
        u0 += (u1 - u0) * (-x0 / spanX);
        x0 = 0.0f;
    }
    if (y0 < 0.0f) {
        v0 += (v1 - v0) * (-y0 / spanY);
        y0 = 0.0f;
    }
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    xl = rect_u10_2_round(x0);
    yl = rect_u10_2_round(y0);
    xh = rect_u10_2_round(x1);
    yh = rect_u10_2_round(y1);
    if (xh <= xl || yh <= yl) {
        return;
    }
    {
#if __SIZEOF_POINTER__ > 4
        Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 197
        Gfx *cmd = g_displayListCursor++;
#endif
        gDPTexRect(cmd, xl, yl, xh, yh, 0);
    }
    startS = (s32)(u0 * scaleU);
    startT = (s32)(v0 * scaleV);
#if __SIZEOF_POINTER__ > 4
    gDPHalf1(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((startS >> 5) << 16) | ((startT >> 5) & 0xFFFF));
#else
#line 202
    gDPHalf1(g_displayListCursor++, ((startS >> 5) << 16) | ((startT >> 5) & 0xFFFF));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPHalf2(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (dsdx << 16) | (dtdy & 0xFFFF));
#else
#line 203
    gDPHalf2(g_displayListCursor++, (dsdx << 16) | (dtdy & 0xFFFF));
#endif
}
#line 155
void Rect_EmitTextureRect(s32 left, s32 top, s32 right, s32 bottom, f32 u0, f32 v0, f32 u1, f32 v1) {
    f32 scaleU;
    f32 scaleV;
    s32 dsdx;
    s32 dtdy;
    s32 startS;
    s32 startT;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(g_combineBoundImage, Texture *)->width == 0 || GUEST_GET(g_combineBoundImage, Texture *)->height == 0 || left == right || top == bottom) {
#else
#line 163
    if (g_combineBoundImage->width == 0 || g_combineBoundImage->height == 0 || left == right || top == bottom) {
#endif
        return;
    }
#if __SIZEOF_POINTER__ > 4
    scaleU = GUEST_GET(g_combineBoundImage, Texture *)->width << 10;
#else
#line 166
    scaleU = g_combineBoundImage->width << 10;
#endif
    dsdx = (s32)((u1 - u0) * scaleU) / (right - left + 1);
#if __SIZEOF_POINTER__ > 4
    scaleV = GUEST_GET(g_combineBoundImage, Texture *)->height << 10;
#else
#line 168
    scaleV = g_combineBoundImage->height << 10;
#endif
    dtdy = (s32)((v1 - v0) * scaleV) / (bottom - top + 1);
    {
#if __SIZEOF_POINTER__ > 4
        Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 171
        Gfx *cmd = g_displayListCursor++;
#endif
        gDPTexRect(cmd, left * 4, top * 4, (right + 1) * 4, (bottom + 1) * 4, 0);
    }
    startS = u0 * scaleU;
    startT = v0 * scaleV;
#if __SIZEOF_POINTER__ > 4
    gDPHalf1(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((startS >> 5) << 16) | ((startT >> 5) & 0xFFFF));
#else
#line 176
    gDPHalf1(g_displayListCursor++, ((startS >> 5) << 16) | ((startT >> 5) & 0xFFFF));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPHalf2(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (dsdx << 16) | (dtdy & 0xFFFF));
#else
#line 177
    gDPHalf2(g_displayListCursor++, (dsdx << 16) | (dtdy & 0xFFFF));
#endif
}

#if defined(VERSION_US)
char s_RectSLOW5TText[8] =
    "_SLOW5_T";
#endif

/* ROM-grounded data: src/g_rect_DrawRectConstantWords_Rect.c */
const float g_rect_DrawRectConstantWords[1] = {
    1.0f,
};

#if defined(VERSION_EU)
unsigned int k_RectEncodedWordsBlock1[3] = {
    0x0800FF88, 0x011A011F, 0x011B011C,
};
#endif

#if defined(VERSION_DE)
float k_RectEncodedWords[3] = {
    0.01f, 1.2f, 0.05f,
};
#endif
