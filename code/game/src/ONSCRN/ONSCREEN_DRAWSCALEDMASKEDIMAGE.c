#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "include_asm.h"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "TYPES.H"
#include "abi.h"
#include <stdlib.h>
#include <string.h>
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/HUD_COUNTER.H"
#include "renderer/r_font.h"
extern size_t R_ConsoleMissingGlyphs(int language, char *out, size_t cap); /* renderer/r_console.h */

/* 802A8A94_3.CPP */
void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY) {
    const s32 language = g_creditsTextDrawingEnabled;
    f32 w = g_tutorialStatusBars.width * scaleX;
    const f32 h = g_tutorialStatusBars.height * scaleY;
    if (centred) {
        const f32 square = Hud_TextAspectScale();
        const f32 limit = Hud_LineLimit((f32)g_hudReferenceViewportWidth, Hud_PanelWidth(), square);
        const f32 width = OnScreen_FitLine(text, language, limit, &w);
        if (width <= 0)
            return;
        x -= width * 0.5f * square;
    }
    if (shadow)
        OnScreen_DrawTextGlyphs(text, x, y, w, h, 1, alpha, language);
    OnScreen_DrawTextGlyphs(text, x, y, w, h, 0, alpha, language);
}

void Onscrn_DrawText(void * text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY) {
    Onscrn_DrawTextF(text, (f32)x, (f32)y, alpha, centred, shadow, scaleX, scaleY);
}

extern void OnScreen_SetupTextRendering(void);
extern void OnScreen_LoadTextTileModeOne(void);
extern void OnScreen_SetTextColors(s32 er, s32 eg, s32 eb, s32 pr, s32 pg, s32 pb);
extern void OnScreen_SetTextScale(f32 sx, f32 sy);
#include "PORT/FRAME_RATE_HUD.H"

/* Format rate (clamped to 0..9999) as "N FPS" into out (at least 16 bytes) and return the character count. */
static s32 onscrn_format_frame_rate(s32 rate, u8 *out) {
    u8 digits[8];
    s32 n = 0;
    s32 i = 0;
    s32 value = rate < 0 ? 0 : (rate > 9999 ? 9999 : rate);

    do {
        digits[n++] = (u8)('0' + (value % 10));
        value /= 10;
    } while (value != 0);
    while (n > 0) {
        out[i++] = digits[--n];
    }
    out[i++] = ' ';
    out[i++] = 'F';
    out[i++] = 'P';
    out[i++] = 'S';
    out[i] = '\0';
    return i;
}

/* The glyph scale of the frame counter: the screen's HUD reference scale, taking the glyph from its tile mode 1 height
   to FRAME_RATE_HEIGHT_REF reference pixels. */
static f32 onscrn_frame_rate_scale_x(f32 screenWidth) {
    return screenWidth * HUD_PER_REF_W * (FRAME_RATE_HEIGHT_REF / FRAME_RATE_GLYPH_PX);
}

static f32 onscrn_frame_rate_scale_y(f32 screenHeight) {
    return screenHeight * HUD_PER_REF_H * (FRAME_RATE_HEIGHT_REF / FRAME_RATE_GLYPH_PX);
}

/* Where the frame counter sits on a screen of screenWidth by screenHeight game pixels: the top left corner, inset by
   FRAME_RATE_MARGIN so it never collides with the bottom right Frag Tag monkey or CTF flag icons, the top center timer,
   the top right score feed or the bottom left health and ammo. */
void Onscrn_FrameRateLayout(s32 rate, f32 screenWidth, f32 screenHeight, f32 *box) {
    u8 label[16];
    s32 len = onscrn_format_frame_rate(rate, label);
    f32 left = screenWidth * FRAME_RATE_MARGIN;
    f32 top = screenHeight * FRAME_RATE_MARGIN;

    box[0] = left;
    box[1] = top;
    box[2] = left + (f32)len * FRAME_RATE_GLYPH_PX * onscrn_frame_rate_scale_x(screenWidth);
    box[3] = top + FRAME_RATE_GLYPH_PX * onscrn_frame_rate_scale_y(screenHeight);
}

/* Draw the frame counter as a compact "N FPS" label in the top left corner using HUD text tile mode 1, preserving
   global text style state afterwards. */
void Onscrn_DrawFrameRate(s32 rate, f32 screenWidth, f32 screenHeight, s32 alpha) {
    u8 label[16];
    f32 box[4];
    f32 drawScaleX = onscrn_frame_rate_scale_x(screenWidth);
    f32 drawScaleY = onscrn_frame_rate_scale_y(screenHeight);
    FontStyle savedStyle;
    s32 savedLang;

    if (rate < 0) {
        return;
    }
    onscrn_format_frame_rate(rate, label);
    Onscrn_FrameRateLayout(rate, screenWidth, screenHeight, box);
    savedStyle = g_tutorialStatusBars;
    savedLang = g_creditsTextDrawingEnabled;
    OnScreen_SetupTextRendering();
    OnScreen_LoadTextTileModeOne();
    OnScreen_SetTextColors(255, 255, 200, 86, 71, 47);
    g_tutorialStatusBars.shadowX = 1;
    g_tutorialStatusBars.shadowY = 1;
    OnScreen_SetTextScale(drawScaleX, drawScaleY);
    Onscrn_DrawTextF(label, box[0], box[1], alpha, 0, 1, 1.0f, 1.0f);
    g_tutorialStatusBars = savedStyle;
    g_creditsTextDrawingEnabled = savedLang;
}
#line 99

extern bool UI_SceneActive(void);                                       /* ui/ui_scene.h */
extern size_t R_FontMissingGlyphs(int language, char *out, size_t cap); /* renderer/r_console.h */

/* The renderer draws a declarative page and the console from the font cache, which holds only what the game has drawn.
   The characters the cache lacks are drawn here once, at no opacity, so the game's glyph path hands them to the cache. */
void Onscrn_WarmFontCache(f32 screenWidth, f32 screenHeight) {
    FontStyle savedStyle;
    s32 savedLang;

    if (UI_SceneActive()) {
        /* A declarative page draws its words from the font cache, which holds only what the game has drawn. A page that
           opens before any text has (a start that skips the intro) finds it empty, so the digits and capitals it lacks
           are drawn here once at no opacity and the cache learns them. */
        char absent[64];

        if (R_FontMissingGlyphs((int)g_creditsTextDrawingEnabled, absent, sizeof absent) > 0) {
            savedStyle = g_tutorialStatusBars;
            savedLang = g_creditsTextDrawingEnabled;
            OnScreen_SetupTextRendering();
            OnScreen_LoadTextTileModeOne();
            OnScreen_SetTextScale(screenWidth * HUD_PER_REF_W * (9.0f / FRAME_RATE_GLYPH_PX),
                                  screenHeight * HUD_PER_REF_H * (9.0f / FRAME_RATE_GLYPH_PX));
            Onscrn_DrawTextF(absent, 0.0f, 0.0f, 0, 0, 0, 1.0f, 1.0f);
            g_tutorialStatusBars = savedStyle;
            g_creditsTextDrawingEnabled = savedLang;
        }
    }
    {
        /* The console draws its own text from the font cache. The characters the cache lacks are drawn here once, at no
           opacity, so the game's glyph path hands them to the cache. */
        char missing[64];

        if (R_ConsoleMissingGlyphs((int)g_creditsTextDrawingEnabled, missing, sizeof missing) > 0) {
            savedStyle = g_tutorialStatusBars;
            savedLang = g_creditsTextDrawingEnabled;
            OnScreen_SetupTextRendering();
            OnScreen_LoadTextTileModeOne();
            OnScreen_SetTextScale(screenWidth * HUD_PER_REF_W * (9.0f / FRAME_RATE_GLYPH_PX),
                                  screenHeight * HUD_PER_REF_H * (9.0f / FRAME_RATE_GLYPH_PX));
            Onscrn_DrawTextF(missing, 0.0f, 0.0f, 0, 0, 0, 1.0f, 1.0f);
            g_tutorialStatusBars = savedStyle;
            g_creditsTextDrawingEnabled = savedLang;
        }
    }
}
/* 802A8A94_7.CPP */
/* ROM-grounded data: src/g_maskedImageTextureCoordinateScaleWordsUsRev1_OnscreenDrawscaledmaskedimage.c */
const float g_maskedImageTextureCoordinateScaleWordsUsRev1[1] = {
    4.0f,
};
