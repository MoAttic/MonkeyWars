#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/GFX.H"
#include "gbi.h"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "MENU/PAK/MENU_CREATEMENUFROMTEMPLATE.H"

/* 802A8A94_2.CPP */
extern int Scene_StartWorldEffect(Shared_World *, s32, s32, s32);
extern void Text_DrawTileGrid(CacheResourceNode *, s32, int, s16, f32, f32, s32);
extern void Text_DrawTileGridF(CacheResourceNode *, s32, f32, f32, f32, f32, s32);
#if __SIZEOF_POINTER__ > 4
extern void OnScreen_SetNativeGlyphColors(int, int, int, int, int, int, int);
extern void OnScreen_ClearNativeGlyphColors(void);
extern void OnScreen_SetNativeGlyphKey(int language, int code);
extern int OnScreen_NativeGlyphsExact(void);
#endif
#line 17
extern void Cache_UnlockResource(void *, CacheResourceNode *);

/* The advance and kerning scale follow the currently selected font. */
static inline f32 fontGlyphWidth(void)
{
    f32 result;
    switch (g_creditsTextDrawingEnabled) {
    case 0: result = 24.0f; break;
    case 1: result = 12.0f; break;
    case 3: result = 6.0f; break;
    case 4: case 5: result = 16.0f; break;
    case 2: case 6: result = 8.0f; break;
    default: result = 1.0f; break;
    }
    return result;
}

extern float g_maskedImageRectangleCoordinateScale;

/* Puts a glyph origin on the rectangle coordinate grid. The pen keeps its exact fractional position so advances never
   drift, but every glyph of a string is drawn from a grid point, so equal glyphs get equal rectangle extents wherever
   the pen fell and the spacing between them stays even at any horizontal scale. */
static inline f32 glyphSnapX(f32 x)
{
    f32 grid = g_maskedImageRectangleCoordinateScale;
    s32 units;
    if (grid <= 0.0f) {
        return x;
    }
#if __SIZEOF_POINTER__ > 4
    /* A glyph the native draw takes keeps its exact pen: the draw places it in float, so snapping it to the guest's quarter
       pixel grid would only move it away from where the advance put it. */
    if (OnScreen_NativeGlyphsExact()) {
        return x;
    }
#endif
    x *= grid;
    units = x < 0.0f ? -(s32)(0.5f - x) : (s32)(x + 0.5f);
    return (f32)units / grid;
}

void OnScreen_DrawTextGlyphs(u8 *text, f32 x, f32 y, f32 width, f32 height, s32 shadow, s32 alpha, s32 language)
{
    FontStyle *style = &g_tutorialStatusBars;
    CacheResourceNode *font;
    s32 special = 0;
    s32 resource;
    u8 ch, next, glyph;
    f32 advance, sx, sy, a, b;

#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 43
    gDPPipeSync(g_displayListCursor++);
#endif
    if (shadow) {
#if __SIZEOF_POINTER__ > 4
        gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, alpha);
#else
#line 45
        gDPSetEnvColor(g_displayListCursor++, 0, 0, 0, alpha);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 0, 0, 255);
#else
#line 46
        gDPSetPrimColor(g_displayListCursor++, 0, 0, 0, 0, 0, 255);
#endif
        x += style->shadowX * (g_hudReferenceViewportWidth / 284);
        y += style->shadowY * (g_hudReferenceViewportHeight / 222);
    } else {
#if __SIZEOF_POINTER__ > 4
        gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), style->envR, style->envG, style->envB, alpha);
#else
#line 50
        gDPSetEnvColor(g_displayListCursor++, style->envR, style->envG, style->envB, alpha);
#endif
#if __SIZEOF_POINTER__ > 4
        gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, style->primR, style->primG, style->primB, 255);
#else
#line 51
        gDPSetPrimColor(g_displayListCursor++, 0, 0, style->primR, style->primG, style->primB, 255);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    /* The colours the commands above set, for the native glyph draw (r_nativeGlyph, ONSCREEN_DRAWSCALEDMASKEDIMAGE.c). */
    if (shadow)
        OnScreen_SetNativeGlyphColors(0, 0, 0, 0, 0, 0, alpha);
    else
        OnScreen_SetNativeGlyphColors(style->primR, style->primG, style->primB, style->envR, style->envG, style->envB, alpha);
#endif
    switch (language) {
    default: case 0: resource = 2; break;
    case 1: resource = 1; special = 1; break;
    case 2: case 3: resource = 6; break;
    case 4: case 5: resource = 5; break;
    case 6: resource = 7; break;
    }
    font = GUEST_PTR(Scene_StartWorldEffect(&g_world, resource, 16, 1), void *);
    if (font) {
        while (text && (ch = *text) && ch != 10) {
            next = text[1];
            switch (language) {
            default: case 0:
                glyph = g_fontAlternateGlyphLookup[ch];
                a = fontGlyphWidth();
                b = fontGlyphWidth();
                advance = Menu_GetGlyphAdvance(ch, next, a, b);
                break;
            case 1:
                glyph = g_fontGlyphLookup[ch];
                advance = fontGlyphWidth();
                break;
            case 2:
                glyph = g_fontGlyphLookup[ch];
                advance = fontGlyphWidth();
                break;
            case 3:
                glyph = g_fontGlyphLookup[ch];
                advance = fontGlyphWidth();
                break;
            case 4:
                glyph = ch;
                if (ch == 255) glyph = 255;
                advance = fontGlyphWidth();
                break;
            case 5:
                glyph = ch;
                if (ch == 255) glyph = 255;
                advance = fontGlyphWidth();
                break;
            case 6:
                glyph = ch;
                if (ch == 255) glyph = 255;
                advance = fontGlyphWidth();
                break;
            }
            sx = width;
            sy = height;
            if (special && (glyph == 37 || glyph == 43 || glyph == 61)) {
                sx = g_hudReferenceViewportWidth * (1.0f / 284.0f);
                sy = g_hudReferenceViewportHeight * (1.0f / 222.0f);
            }
            if (glyph != 255) {
#if __SIZEOF_POINTER__ > 4
                /* The first tile the grid draws is kept as this character's glyph in the host's font cache. */
                if (!shadow)
                    OnScreen_SetNativeGlyphKey(language, ch);
#endif
                Text_DrawTileGridF(font, glyph, glyphSnapX(x), y, sx, sy, 1);
#line 107
            }
            x += advance * sx;
            text++;
        }
        Cache_UnlockResource(0, font);
    }
#if __SIZEOF_POINTER__ > 4
    OnScreen_ClearNativeGlyphColors();
#endif
}

/* 800CB2D4.CPP */

