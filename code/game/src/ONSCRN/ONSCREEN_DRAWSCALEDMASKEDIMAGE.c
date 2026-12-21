#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "include_asm.h"
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "GFX/OVERLAY_SCRIPT_AND_TEXT_TABLE_VIEWS.H"
#include "TYPES.H"
#include "COMMON/GFX.H"
#include "gbi.h"
#include "abi.h"
#if __SIZEOF_POINTER__ > 4
#include <stdlib.h>
#include <string.h>
#include "renderer/r_font.h"
extern size_t R_ConsoleMissingGlyphs(int language, char *out, size_t cap); /* renderer/r_console.h */
#endif

/* 802A8A94_3.CPP */
/* Draws a text string in the current font style g_tutorialStatusBars: when centring, measures it through Menu_MeasureLine at the style size scaled by the language-dependent factors for g_creditsTextDrawingEnabled, shrinks the scale so it fits 44 pixels inside the screen width g_hudReferenceViewportWidth and shifts x left by half the width. The shadow pass precedes the foreground. */

extern f32 Menu_MeasureLine(u8 *text, f32 size, f32 spacing);
void Onscrn_DrawTextF(void * text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY) {
    FontStyle *style;
    f32 sizeFactor;
    f32 spacing;
    f32 size;
    f32 width;
    volatile f32 measured;
    f32 limit;
    f32 ratio;
    f32 fx;
    f32 fy;
    f32 w;
    f32 h;
    s32 language;

    style = &g_tutorialStatusBars;
    fx = x;
    if (centred) {
        switch (g_creditsTextDrawingEnabled) {
        case 0: sizeFactor = 24.0f; break;
        case 1: sizeFactor = 12.0f; break;
        case 3: sizeFactor = 6.0f; break;
        case 4: case 5: sizeFactor = 16.0f; break;
        case 2: case 6: sizeFactor = 8.0f; break;
        default: sizeFactor = 1.0f; break;
        }
        size = style->width * scaleX * sizeFactor;
        spacing = size; /* a fixed advance glyph steps size wide when drawn, so it measures the same */
        measured = Menu_MeasureLine(text, size, spacing);
        width = measured;
        limit = g_hudReferenceViewportWidth - 44;
        if (limit < width) {
            /* Read again inside the branch: the guest runs with FPU traps on, and an empty or unmeasurable line (width 0)
             * must never reach the divide, which the compiler would otherwise do ahead of the test. */
            width = measured;
            ratio = limit / width;
            scaleX *= ratio;
            width *= ratio;
        }
        fx -= width * 0.5f;
    }
    w = style->width * scaleX;
    h = style->height * scaleY;
    language = g_creditsTextDrawingEnabled;
    fy = y;
    if (shadow) {
        OnScreen_DrawTextGlyphs(text, fx, fy, w, h, 1, alpha, language);
    }
    OnScreen_DrawTextGlyphs(text, fx, fy, w, h, 0, alpha, language);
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

#if __SIZEOF_POINTER__ > 4
#include "renderer/r_overlay_text.h"
extern void *ESmem_AllocateFrameHeapHigh(s32 size);
extern bool UI_SceneActive(void);                                       /* ui/ui_scene.h */
extern size_t R_FontMissingGlyphs(int language, char *out, size_t cap); /* renderer/r_console.h */
extern void SetN64_DrawColorRectangle(void *unused, u8 *color, s32 left, s32 top, s32 right, s32 bottom);

/* The host's overlay text (the options screen and the in game console, code/renderer/r_overlay_text.h) as one more
   item of the frame's list: an opaque panel centred on the screen, a highlight under the selected line and the lines in the
   game's canonical font (capitals, as the menus draw), through the same glyph path as the frame counter. The glyph height
   is the text scale the host asked for, cut down until the longest line and the line count fit the screen. Only the
   reference scale of the screen is used, so the layout holds at every output size. */
void Onscrn_DrawHostOverlay(f32 screenWidth, f32 screenHeight) {
    char *text;
    int selected = -1;
    int maxScale = 2;
    u32 length;
    u32 lines = 1;
    u32 cols = 0;
    u32 run = 0;
    u32 i;
    f32 heightRef;
    f32 fit;
    f32 scaleX;
    f32 scaleY;
    f32 cellW;
    f32 cellH;
    f32 lineH;
    f32 panelW;
    f32 panelH;
    f32 ox;
    f32 oy;
    u32 line;
    u8 panel[4] = {20, 20, 31, 255};
    u8 light[4] = {56, 56, 107, 255};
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
    if (!R_OverlayTextWanted()) {
        return;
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
    length = (u32)R_OverlayTextGet(0, 0, &selected, &maxScale);
    if (length == 0) {
        return;
    }
    text = (char *)ESmem_AllocateFrameHeapHigh((s32)length + 1);
    if (text == 0) {
        return;
    }
    R_OverlayTextGet(text, length + 1, &selected, &maxScale);
    for (i = 0; i < length; i++) {
        if (text[i] >= 'a' && text[i] <= 'z') {
            text[i] = (char)(text[i] - 'a' + 'A');
        }
        if (text[i] == '\n') {
            lines++;
            run = 0;
        } else {
            run++;
            if (run > cols) {
                cols = run;
            }
        }
    }
    if (cols == 0) {
        return;
    }
    /* The glyph height in reference pixels: what the host asked for, and no more than lets the longest line fill 90
       percent of the width and the lines (with their line gap) 90 percent of the height. */
    heightRef = (f32)maxScale * 4.5f;
    fit = 0.9f * HUD_REF_W / (f32)(cols + 2);
    if (fit < heightRef) {
        heightRef = fit;
    }
    fit = 0.9f * HUD_REF_H / ((f32)(lines + 2) * 1.25f);
    if (fit < heightRef) {
        heightRef = fit;
    }
    scaleX = screenWidth * HUD_PER_REF_W * (heightRef / FRAME_RATE_GLYPH_PX);
    scaleY = screenHeight * HUD_PER_REF_H * (heightRef / FRAME_RATE_GLYPH_PX);
    cellW = FRAME_RATE_GLYPH_PX * scaleX;
    cellH = FRAME_RATE_GLYPH_PX * scaleY;
    lineH = cellH * 1.25f;
    panelW = (f32)(cols + 2) * cellW;
    panelH = (f32)(lines + 2) * lineH;
    ox = (screenWidth - panelW) * 0.5f;
    oy = (screenHeight - panelH) * 0.5f;
    SetN64_DrawColorRectangle(0, panel, (s32)ox, (s32)oy, (s32)(ox + panelW), (s32)(oy + panelH));
    if (selected >= 0 && (u32)selected < lines) {
        SetN64_DrawColorRectangle(0, light, (s32)ox, (s32)(oy + lineH * (f32)(1 + selected)), (s32)(ox + panelW),
                                  (s32)(oy + lineH * (f32)(2 + selected)));
    }
    savedStyle = g_tutorialStatusBars;
    savedLang = g_creditsTextDrawingEnabled;
    OnScreen_SetupTextRendering();
    OnScreen_LoadTextTileModeOne();
    OnScreen_SetTextScale(scaleX, scaleY);
    line = 0;
    i = 0;
    while (i <= length) {
        u32 start = i;
        while (i < length && text[i] != '\n') {
            i++;
        }
        text[i] = '\0';
        if (i > start) {
            if ((s32)line == selected) {
                OnScreen_SetTextColors(255, 255, 200, 86, 71, 47);
            } else {
                OnScreen_SetTextColors(210, 210, 210, 60, 60, 60);
            }
            g_tutorialStatusBars.shadowX = 1;
            g_tutorialStatusBars.shadowY = 1;
            Onscrn_DrawTextF(text + start, ox + cellW, oy + lineH * (f32)(1 + line), 255, 0, 1, 1.0f, 1.0f);
        }
        line++;
        i++;
    }
    g_tutorialStatusBars = savedStyle;
    g_creditsTextDrawingEnabled = savedLang;
}
#endif
/* 802A8A94_7.CPP */
/* ROM-grounded data: src/g_maskedImageTextureCoordinateScaleWordsUsRev1_OnscreenDrawscaledmaskedimage.c */
const float g_maskedImageTextureCoordinateScaleWordsUsRev1[1] = {
    4.0f,
};
