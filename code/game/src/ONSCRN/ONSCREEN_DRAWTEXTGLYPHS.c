#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WORLD.H"
#include "COMMON/SHAREDTRACKOBJECTPREFIX.H"
#include "COMMON/TEXTLAYERMETRICS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "MENU/PAK/MENU_CREATEMENUFROMTEMPLATE.H"

/* 802A8A94_2.CPP */
extern void *Scene_StartWorldEffect(Shared_World *, s32, s32, s32);
extern void Text_DrawTileGridF(void *, s32, f32, f32, f32, f32, s32, u32, int, int);
extern void Cache_UnlockResource(void *, CacheResourceNode *);

typedef struct {
    s32 resource;
    f32 cell;
} TextFont;

static const TextFont fonts[] = {{2, 24}, {1, 12}, {6, 8}, {6, 6}, {5, 16}, {5, 16}, {7, 8}};

static int validFont(s32 language)
{
    return (u32)language < sizeof fonts / sizeof fonts[0];
}

f32 OnScreen_GetGlyphWidth(void)
{
    return validFont(g_creditsTextDrawingEnabled) ? fonts[g_creditsTextDrawingEnabled].cell : 0;
}

typedef struct {
    u8 index;
    int icon;
    f32 advance;
} TextStep;

static TextStep glyphStep(const u8 *text, s32 language)
{
    const u8 ch = text[0];
    const f32 cell = fonts[language].cell;
    if (language == 0)
        return (TextStep){g_fontAlternateGlyphLookup[ch], 0, Menu_GetGlyphAdvance(ch, text[1], cell, cell)};
    const u8 index = language <= 3 ? g_fontGlyphLookup[ch] : ch;
    const int icon = language == 1 && (index == 37 || index == 43 || index == 61);
    return (TextStep){index, icon, cell};
}

/* Icons keep their viewport scale when the rest of a line shrinks to fit. */
f32 OnScreen_FitLine(const u8 *text, s32 language, f32 limit, f32 *scale)
{
    f32 cells = 0, icons = 0;
    if (!validFont(language) || limit <= 0)
        return 0;
    while (text && *text && *text != '\n') {
        const TextStep step = glyphStep(text++, language);
        if (step.icon)
            icons += step.advance * (g_hudReferenceViewportWidth / 284.0f);
        else
            cells += step.advance;
    }
    if (cells > 0 && cells * *scale + icons > limit) {
        if (icons >= limit)
            return 0;
        *scale = (limit - icons) / cells;
    }
    return icons + cells * *scale;
}

void OnScreen_DrawTextGlyphs(u8 *text, f32 x, f32 y, f32 width, f32 height, s32 shadow, s32 alpha, s32 language)
{
    if (!validFont(language))
        return;
    FontStyle *style = &g_tutorialStatusBars;
    u32 rgba = (u8)alpha;
    if (shadow) {
        x += style->shadowX * (g_hudReferenceViewportWidth / 284.0f);
        y += style->shadowY * (g_hudReferenceViewportHeight / 222.0f);
    } else {
        rgba |= ((u32)(u8)style->primR << 24) | ((u32)(u8)style->primG << 16) | ((u32)(u8)style->primB << 8);
    }
    CacheResourceNode *font = ((void *)(uintptr_t)(Scene_StartWorldEffect(&g_world, fonts[language].resource, 16, 1)));
    if (!font)
        return;
    while (text && *text && *text != '\n') {
        const TextStep step = glyphStep(text, language);
        const f32 sx = step.icon ? g_hudReferenceViewportWidth / 284.0f : width;
        const f32 sy = step.icon ? g_hudReferenceViewportHeight / 222.0f : height;
        if (step.index != 255)
            Text_DrawTileGridF(font, step.index, x, y, sx, sy, 1, rgba, shadow ? -1 : language, *text);
        x += step.advance * sx;
        ++text;
    }
    Cache_UnlockResource(0, font);
}

