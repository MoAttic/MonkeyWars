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
#include "renderer/r_item_place.h"
#include "renderer/r_glyph.h"
#include "ui/ui_image.h"
#include "renderer/r_font.h"
extern size_t R_ConsoleMissingGlyphs(int language, char *out, size_t cap); /* renderer/r_console.h */
#include "renderer/r_queue.h"
#endif

/* 802A8A94_3.CPP */
/* Draws a text string in the current font style g_tutorialStatusBars: when centring, measures it through Menu_MeasureLine at the style size scaled by the language-dependent factors for g_creditsTextDrawingEnabled, shrinks the scale so it fits 44 pixels inside the screen width g_hudReferenceViewportWidth and shifts x left by half the width; then sets the environment colour from the style with the given alpha and the primitive colour from the style, and draws the string through OnScreen_DrawTextGlyphs, first as a shadow when requested. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 13
extern Gfx *g_displayListCursor;
#endif
extern f32 Menu_MeasureLine(u8 *text, f32 size, f32 spacing);

static inline s32 onscrn_u10_2_round(f32 value) {
#if __SIZEOF_POINTER__ > 4
    /* The native path keeps the sign: a sprite above its panel is cut by the scissor, not slid down by a clamp. */
    return (s32)R_PlaceRoundU10_2(value);
#else
    if (value <= 0.0f) {
        return 0;
    }
    return (s32)(value + 0.5f);
#endif
}

/* Rounds to the nearest U10.2 unit, half away from zero, keeping the sign so a rectangle left of or above the screen still clips. Truncating instead cut every edge toward zero by a varying fraction, so equal glyphs came out a quarter pixel wider or narrower depending on where they landed. */
static inline s32 onscrn_u10_2_round_signed(f32 value) {
    if (value < 0.0f) {
        return -(s32)(0.5f - value);
    }
    return (s32)(value + 0.5f);
}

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
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 60
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (u32)((style->envR)), (u32)((style->envG)), (u32)((style->envB)), (u32)((alpha)));
#else
#line 61
    gDPSetEnvColor(g_displayListCursor++, (u32)((style->envR)), (u32)((style->envG)), (u32)((style->envB)), (u32)((alpha)));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, (u32)((style->primR)), (u32)((style->primG)), (u32)((style->primB)), 255);
#else
#line 62
    gDPSetPrimColor(g_displayListCursor++, 0, 0, (u32)((style->primR)), (u32)((style->primG)), (u32)((style->primB)), 255);
#endif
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

/* Emits the render-state display-list prologue for a flat colour pass: pipeline sync, one-cycle
   mode, the two combiner/mode presets through Geometry_SetCombineMode_GeometryDrawcharactereffectparts and Geometry_SetModePreset, the environment
   colour from the argument with full alpha bits, texture enable and the texture-filter, colour-dither
   and alpha-dither mode words, the alpha dither chosen by g_frontendCurrentVideoModeIndex. */

extern void Geometry_SetCombineMode(u32 mode);
extern s32 Geometry_SetModePreset(s32 tailEnum);

#if __SIZEOF_POINTER__ > 4
/* The opacity of the sprite pass in force (the environment alpha Onscrn_SetupSpriteMode set), for the native draw. */
static s32 onscrn_spriteAlpha = 255;
/* The environment colour of the sprite pass in force: white until a sprite sets its own (the damage flash, the weapon wheel). */
static s32 onscrn_spriteRed = 255, onscrn_spriteGreen = 255, onscrn_spriteBlue = 255;

/* Draws a masked image (16 bit colour texels and a 4 bit opacity image of the same size, the pair the HUD's tile grids
   hand the draw) as one native textured rectangle packet in the list, in place of the texture loads and the rectangle.
   The rectangle is in the colour image's pixels, the surface the HUD lays out on. Returns 1 when it is written and 0 when the
   guest's commands must draw it (the switch is off, an edge is off screen). N64 quirks erased: the texture memory
   loads and the 8 byte row lines. Look kept: the opacity cut out and the sprite pass opacity. */
static int onscrn_native_masked(const void *colors, const void *opacity, f32 x0, f32 y0, f32 x1, f32 y1, int width,
                                int height) {
    UI_Image image;
    uint8_t *rgba;
    uint32_t words[8];
    int ok;

    if (!UI_ImagesPart("masked") || colors == 0 || opacity == 0) {
        return 0;
    }
    rgba = UI_ImageComposeMasked((const uint8_t *)colors, (const uint8_t *)opacity, width, height);
    if (rgba == 0) {
        return 0;
    }
    memset(&image, 0, sizeof(image));
    image.pixels = rgba;
    image.pixel_type = UI_PIXEL_RGBA8;
    image.width = width;
    image.height = height;
    image.stride = width;
    image.rows = height;
    image.mask_component = 1;
    image.prim_alpha = 1;
    image.color = UI_ImageEnvColor(onscrn_spriteRed, onscrn_spriteGreen, onscrn_spriteBlue, onscrn_spriteAlpha);
    image.surface_w = (f32)g_hudReferenceViewportWidth;
    image.surface_h = (f32)g_hudReferenceViewportHeight;
    image.x0 = x0;
    image.y0 = y0;
    image.x1 = x1;
    image.y1 = y1;
    image.u0 = 0.0f;
    image.v0 = 0.0f;
    image.u1 = 1.0f;
    image.v1 = 1.0f;
    ok = UI_ImagePacket(&image, words);
    free(rgba);
    if (!ok) {
        return 0;
    }
    R_QueueTexrectWords(GUEST_GET(g_displayListCursor, Gfx *), words);
    return 1;
}
#endif

#if __SIZEOF_POINTER__ > 4
static Gfx *onscrn_next_gfx(void) { return (Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)); }
#endif

/* Sets the environment colour of the sprite pass, the tint its texels take, and writes the guest's command for it. */
void Onscrn_SetSpriteEnvColor(u32 rgba) {
    u32 red = (rgba >> 24u) & 0xFFu;
    u32 green = (rgba >> 16u) & 0xFFu;
    u32 blue = (rgba >> 8u) & 0xFFu;
    u32 alpha = rgba & 0xFFu;
#if __SIZEOF_POINTER__ > 4
    Gfx *cmd = onscrn_next_gfx();
    onscrn_spriteRed = (s32)red;
    onscrn_spriteGreen = (s32)green;
    onscrn_spriteBlue = (s32)blue;
    onscrn_spriteAlpha = (s32)alpha;
    cmd->words.w0 = (u32)G_SETENVCOLOR << 24u;
    cmd->words.w1 = rgba;
#else
    gDPSetEnvColor(g_displayListCursor++, red, green, blue, alpha);
#endif
}

void Onscrn_SetupSpriteMode(s32 color) {
#if __SIZEOF_POINTER__ > 4
    onscrn_spriteAlpha = color;
    onscrn_spriteRed = onscrn_spriteGreen = onscrn_spriteBlue = 255;
#endif
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(onscrn_next_gfx());
#else
#line 109
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCycleType(onscrn_next_gfx(), G_CYC_2CYCLE);
#else
#line 110
    gDPSetCycleType(g_displayListCursor++, G_CYC_2CYCLE);
#endif
    Geometry_SetCombineMode(27);
    Geometry_SetModePreset(25);
    {
#if __SIZEOF_POINTER__ > 4
        Gfx *cmd = onscrn_next_gfx();
#else
#line 114
        Gfx *cmd = g_displayListCursor++;
#endif
        gDPSetEnvColor(cmd, 255, 255, 255, color);
    }
#if __SIZEOF_POINTER__ > 4
    gSPTexture(onscrn_next_gfx(), 32768, 32768, 0, 0, G_ON);
#else
#line 117
    gSPTexture(g_displayListCursor++, 32768, 32768, 0, 0, G_ON);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetTextureLUT(onscrn_next_gfx(), G_TT_NONE);
#else
#line 118
    gDPSetTextureLUT(g_displayListCursor++, G_TT_NONE);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetTexturePersp(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TP_NONE);
#else
#line 119
    gDPSetTexturePersp(g_displayListCursor++, G_TP_NONE);
#endif
#if __SIZEOF_POINTER__ > 4
    if (g_frontendCurrentVideoModeIndex == 0) { gDPSetTextureFilter(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TF_POINT); } else { gDPSetTextureFilter(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TF_BILERP); }
#else
#line 120
    if (g_frontendCurrentVideoModeIndex == 0) { gDPSetTextureFilter(g_displayListCursor++, G_TF_POINT); } else { gDPSetTextureFilter(g_displayListCursor++, G_TF_BILERP); }
#endif
}

void OnScreen_DrawTextureWithOpacity(void *pTexture, void *pOpacity, int XPos, int YPos, int TextureWidth, int TextureHeight) {
#if __SIZEOF_POINTER__ > 4
    if (onscrn_native_masked(pTexture, pOpacity, (f32)XPos, (f32)YPos, (f32)(XPos + TextureWidth), (f32)(YPos + TextureHeight), TextureWidth, TextureHeight)) {
        return;
    }
#endif
#if __SIZEOF_POINTER__ > 4
    { gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 1, GUEST_WORD(u32, pOpacity)); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (u32)((((((TextureWidth*TextureHeight+3)>>2)-1)<2047?(((TextureWidth*TextureHeight+3)>>2)-1):2047))), (u32)((((1<<11)+(1>(TextureWidth/16)?1:(TextureWidth/16))-1)/(1>(TextureWidth/16)?1:(TextureWidth/16))))); gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_4b, (u32)(((((TextureWidth>>1)+7)>>3))), 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
    { gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, GUEST_WORD(u32, pTexture)); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (u32)((((TextureWidth*TextureHeight-1)<2047?(TextureWidth*TextureHeight-1):2047))), (u32)((((1<<11)+(1>(TextureWidth*2/8)?1:(TextureWidth*2/8))-1)/(1>(TextureWidth*2/8)?1:(TextureWidth*2/8))))); gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, (u32)((((TextureWidth*2)+7)>>3)), 0, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
#else
#line 124
    { gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 1, (u32)pOpacity); gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(g_displayListCursor++); gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (u32)((((((TextureWidth*TextureHeight+3)>>2)-1)<2047?(((TextureWidth*TextureHeight+3)>>2)-1):2047))), (u32)((((1<<11)+(1>(TextureWidth/16)?1:(TextureWidth/16))-1)/(1>(TextureWidth/16)?1:(TextureWidth/16))))); gDPPipeSync(g_displayListCursor++); gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_4b, (u32)(((((TextureWidth>>1)+7)>>3))), 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
    { gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, (u32)pTexture); gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(g_displayListCursor++); gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (u32)((((TextureWidth*TextureHeight-1)<2047?(TextureWidth*TextureHeight-1):2047))), (u32)((((1<<11)+(1>(TextureWidth*2/8)?1:(TextureWidth*2/8))-1)/(1>(TextureWidth*2/8)?1:(TextureWidth*2/8))))); gDPPipeSync(g_displayListCursor++); gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, (u32)((((TextureWidth*2)+7)>>3)), 0, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
    gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_4b, (u32)((TextureWidth/16)), 256, 1, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#else
#line 126
    gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_4b, (u32)((TextureWidth/16)), 256, 1, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2)));
#else
#line 127
    gDPSetTileSize(g_displayListCursor++, 1, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2)));
#endif
#if __SIZEOF_POINTER__ > 4
    { Gfx *g=((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))); gDPTexRect(g, XPos<<2, YPos<<2, (XPos+TextureWidth)<<2, (YPos+TextureHeight)<<2, 0); gDPHalf1(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0); gDPHalf2(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (((u32)((1<<10)) & 0xFFFF) << ((16)))|(((u32)((1<<10)) & 0xFFFF) << ((0)))); }
#else
#line 128
    { Gfx *g=g_displayListCursor++; gDPTexRect(g, XPos<<2, YPos<<2, (XPos+TextureWidth)<<2, (YPos+TextureHeight)<<2, 0); gDPHalf1(g_displayListCursor++, 0); gDPHalf2(g_displayListCursor++, (((u32)((1<<10)) & 0xFFFF) << ((16)))|(((u32)((1<<10)) & 0xFFFF) << ((0)))); }
#endif
}

void OnScreen_DrawScaledMaskedImage(void *pTexture, void *pOpacity, float XPos, float YPos, int TextureWidth, int TextureHeight, float ScaleX, float ScaleY) {
 int dsdx=1024,dtdy; int xl,yl,xh,yh;
#if __SIZEOF_POINTER__ > 4
 if(onscrn_native_masked(pTexture, pOpacity, XPos, YPos, XPos+TextureWidth*ScaleX, YPos+TextureHeight*ScaleY, TextureWidth, TextureHeight)) return;
#endif
 if(ScaleX!=0.0f) dsdx=dsdx/ScaleX;
 dtdy=1024;
 if(ScaleY!=0.0f) dtdy=dtdy/ScaleY;
 xl=onscrn_u10_2_round_signed(XPos*g_maskedImageTextureCoordinateScale); xh=onscrn_u10_2_round_signed((XPos+TextureWidth*ScaleX)*g_maskedImageTextureCoordinateScale);
 yl=onscrn_u10_2_round_signed(YPos*g_maskedImageTextureCoordinateScale); yh=onscrn_u10_2_round_signed((YPos+TextureHeight*ScaleY)*g_maskedImageTextureCoordinateScale);

#if __SIZEOF_POINTER__ > 4
    { gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 1, GUEST_WORD(u32, pOpacity)); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (u32)((((((TextureWidth*TextureHeight+3)>>2)-1)<2047?(((TextureWidth*TextureHeight+3)>>2)-1):2047))), (u32)((((1<<11)+(1>(TextureWidth/16)?1:(TextureWidth/16))-1)/(1>(TextureWidth/16)?1:(TextureWidth/16))))); gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_4b, (u32)(((((TextureWidth>>1)+7)>>3))), 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
    { gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, GUEST_WORD(u32, pTexture)); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (u32)((((TextureWidth*TextureHeight-1)<2047?(TextureWidth*TextureHeight-1):2047))), (u32)((((1<<11)+(1>(TextureWidth*2/8)?1:(TextureWidth*2/8))-1)/(1>(TextureWidth*2/8)?1:(TextureWidth*2/8))))); gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_RGBA, G_IM_SIZ_16b, (u32)((((TextureWidth*2)+7)>>3)), 0, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
#else
#line 139
    { gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 1, (u32)pOpacity); gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(g_displayListCursor++); gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (u32)((((((TextureWidth*TextureHeight+3)>>2)-1)<2047?(((TextureWidth*TextureHeight+3)>>2)-1):2047))), (u32)((((1<<11)+(1>(TextureWidth/16)?1:(TextureWidth/16))-1)/(1>(TextureWidth/16)?1:(TextureWidth/16))))); gDPPipeSync(g_displayListCursor++); gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_4b, (u32)(((((TextureWidth>>1)+7)>>3))), 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
    { gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 1, (u32)pTexture); gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, 0, 0, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(g_displayListCursor++); gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (u32)((((TextureWidth*TextureHeight-1)<2047?(TextureWidth*TextureHeight-1):2047))), (u32)((((1<<11)+(1>(TextureWidth*2/8)?1:(TextureWidth*2/8))-1)/(1>(TextureWidth*2/8)?1:(TextureWidth*2/8))))); gDPPipeSync(g_displayListCursor++); gDPSetTile(g_displayListCursor++, G_IM_FMT_RGBA, G_IM_SIZ_16b, (u32)((((TextureWidth*2)+7)>>3)), 0, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
    gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_4b, (u32)((TextureWidth/16)), 256, 1, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#else
#line 141
    gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_4b, (u32)((TextureWidth/16)), 256, 1, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2)));
#else
#line 142
    gDPSetTileSize(g_displayListCursor++, 1, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2)));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPTexRect(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))),
        (s16)xl > 0 ? (s16)xl : 0, (s16)yl > 0 ? (s16)yl : 0,
        (s16)xh > 0 ? (s16)xh : 0, (s16)yh > 0 ? (s16)yh : 0,
        G_TX_RENDERTILE);
#else
#line 143
    gDPTexRect(g_displayListCursor++,
        (s16)xl > 0 ? (s16)xl : 0, (s16)yl > 0 ? (s16)yl : 0,
        (s16)xh > 0 ? (s16)xh : 0, (s16)yh > 0 ? (s16)yh : 0,
        G_TX_RENDERTILE);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPHalf1(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (((u32)((((short)xl<0 ? ((short)dsdx<0 ? -(((((short)xl*(short)dsdx)>>7))>((0))?((((short)xl*(short)dsdx)>>7)):((0))) : -(((((short)xl*(short)dsdx)>>7))<((0))?((((short)xl*(short)dsdx)>>7)):((0)))) : 0))) & 0xFFFF) << ((16)))
      | (((u32)(((yl<0 ? ((short)dtdy<0 ? -(((((short)yl*(short)dtdy)>>7))>((0))?((((short)yl*(short)dtdy)>>7)):((0))) : -(((((short)yl*(short)dtdy)>>7))<((0))?((((short)yl*(short)dtdy)>>7)):((0)))) : 0))) & 0xFFFF) << ((0))));
#else
#line 147
    gDPHalf1(g_displayListCursor++, (((u32)((((short)xl<0 ? ((short)dsdx<0 ? -(((((short)xl*(short)dsdx)>>7))>((0))?((((short)xl*(short)dsdx)>>7)):((0))) : -(((((short)xl*(short)dsdx)>>7))<((0))?((((short)xl*(short)dsdx)>>7)):((0)))) : 0))) & 0xFFFF) << ((16)))
      | (((u32)(((yl<0 ? ((short)dtdy<0 ? -(((((short)yl*(short)dtdy)>>7))>((0))?((((short)yl*(short)dtdy)>>7)):((0))) : -(((((short)yl*(short)dtdy)>>7))<((0))?((((short)yl*(short)dtdy)>>7)):((0)))) : 0))) & 0xFFFF) << ((0))));
#endif
#if __SIZEOF_POINTER__ > 4
    gDPHalf2(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (((u32)((dsdx)) & 0xFFFF) << ((16)))|(((u32)((dtdy)) & 0xFFFF) << ((0))));
#else
#line 149
    gDPHalf2(g_displayListCursor++, (((u32)((dsdx)) & 0xFFFF) << ((16)))|(((u32)((dtdy)) & 0xFFFF) << ((0))));
#endif
}

/* Appends display-list commands to g_displayListCursor_SimpleDrawcachedmodel that load a 4-bit texture block of the given size and draw it as a texture rectangle at the given position. Adapted from OnScreen_DrawTextureWithOpacity with the palette block and the second texture block removed and its first block's image pointer taken from the texture argument. */

void OnScreen_DrawIntensityTexture(void *pTexture, int XPos, int YPos, int TextureWidth, int TextureHeight) {
#if __SIZEOF_POINTER__ > 4
    { gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 1, GUEST_WORD(u32, pTexture)); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (u32)((((((TextureWidth*TextureHeight+3)>>2)-1)<2047?(((TextureWidth*TextureHeight+3)>>2)-1):2047))), (u32)((((1<<11)+(1>(TextureWidth/16)?1:(TextureWidth/16))-1)/(1>(TextureWidth/16)?1:(TextureWidth/16))))); gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_4b, (u32)(((((TextureWidth>>1)+7)>>3))), 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
#else
#line 155
    { gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 1, (u32)pTexture); gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(g_displayListCursor++); gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (u32)((((((TextureWidth*TextureHeight+3)>>2)-1)<2047?(((TextureWidth*TextureHeight+3)>>2)-1):2047))), (u32)((((1<<11)+(1>(TextureWidth/16)?1:(TextureWidth/16))-1)/(1>(TextureWidth/16)?1:(TextureWidth/16))))); gDPPipeSync(g_displayListCursor++); gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_4b, (u32)(((((TextureWidth>>1)+7)>>3))), 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
#endif
#line 156
#if __SIZEOF_POINTER__ > 4
    { Gfx *g=((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))); gDPTexRect(g, XPos<<2, YPos<<2, (XPos+TextureWidth)<<2, (YPos+TextureHeight)<<2, 0); gDPHalf1(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0); gDPHalf2(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (((u32)((1<<10)) & 0xFFFF) << ((16)))|(((u32)((1<<10)) & 0xFFFF) << ((0)))); }
#else
#line 156
    { Gfx *g=g_displayListCursor++; gDPTexRect(g, XPos<<2, YPos<<2, (XPos+TextureWidth)<<2, (YPos+TextureHeight)<<2, 0); gDPHalf1(g_displayListCursor++, 0); gDPHalf2(g_displayListCursor++, (((u32)((1<<10)) & 0xFFFF) << ((16)))|(((u32)((1<<10)) & 0xFFFF) << ((0)))); }
#endif
}

/* Appends display-list commands to g_displayListCursor_SimpleDrawcachedmodel that load a 4-bit texture block of the given size and draw it as a texture rectangle at a floating-point position, stretched by the given horizontal and vertical scales with the texture steps divided by them. Adapted from OnScreen_DrawIntensityTexture with the position made floating point, the rectangle corners scaled by g_maskedImageRectangleCoordinateScale and the scale factors applied to the extent and the texture step. */

#if __SIZEOF_POINTER__ > 4
/* The colours of the glyphs OnScreen_DrawTextGlyphs is drawing, for the native glyph draw (r_nativeGlyph). The guest takes
 * them from the primitive and environment colour commands written just before, which the draw cannot read back, so the
 * text path hands them over here and clears them when its string ends. Any other caller of the glyph rectangle has no
 * colours here and keeps its guest commands. */
static int onscrn_glyphColorsSet;
static u8 onscrn_glyphPrim[3];
static u8 onscrn_glyphEnv[3];
static u8 onscrn_glyphEnvAlpha;

void OnScreen_SetNativeGlyphColors(int primR, int primG, int primB, int envR, int envG, int envB, int envAlpha) {
    onscrn_glyphPrim[0] = (u8)primR;
    onscrn_glyphPrim[1] = (u8)primG;
    onscrn_glyphPrim[2] = (u8)primB;
    onscrn_glyphEnv[0] = (u8)envR;
    onscrn_glyphEnv[1] = (u8)envG;
    onscrn_glyphEnv[2] = (u8)envB;
    onscrn_glyphEnvAlpha = (u8)(envAlpha < 0 ? 0 : envAlpha > 255 ? 255 : envAlpha);
    onscrn_glyphColorsSet = 1;
}

/* 1 when the glyphs of the text path are drawn natively, so their pen stays exact (ONSCREEN_DRAWTEXTGLYPHS.c). */
int OnScreen_NativeGlyphsExact(void) {
    return R_GlyphNativeDraws() && (R_GlyphMode != 0 || UI_ImagesPart("glyph"));
}

void OnScreen_ClearNativeGlyphColors(void) {
    onscrn_glyphColorsSet = 0;
}

/* The character the next glyph tile belongs to: the first tile OnScreen_DrawScaledIntensityTexture draws after this is kept
   in the host's font cache (renderer/r_font.h) as that character's glyph. */
static int onscrn_glyphKeyValid;
static int onscrn_glyphKeyLanguage;
static int onscrn_glyphKeyCode;

void OnScreen_SetNativeGlyphKey(int language, int code) {
    onscrn_glyphKeyValid = 1;
    onscrn_glyphKeyLanguage = language;
    onscrn_glyphKeyCode = code;
}
#endif

/* The texture step of one rectangle axis, 1.0 in S5.10 over the scale (1.0 when the scale is 0, a glyph drawn at no size).
 * The scale is read again inside the branch so the divide never runs ahead of the test: the guest runs with FPU traps on
 * and a speculated divide by zero would stop the game on a message scaled to nothing. */
static int onscrn_texel_step(f32 scale) {
    volatile f32 held = scale;
    if (held != 0.0f) {
        const f32 divisor = held;
        return (int)((f32)(1 << 10) / divisor);
    }
    return 1 << 10;
}

void OnScreen_DrawScaledIntensityTexture(void *pTexture, f32 XPos, f32 YPos, int TextureWidth, int TextureHeight, f32 ScaleX, f32 ScaleY) {
    int dsdx;
    int dtdy;
    int xl, yl, xh, yh;
#if __SIZEOF_POINTER__ > 4
    uint64_t nativeId = 0;
    /* r_nativeGlyph asks for the mode. With the native menu switch on and no mode asked, a glyph is drawn natively in
       place of the guest's commands (mode 2), so the text of the frame is native like the rest of its UI. */
    int glyphMode = R_GlyphMode != 0 ? R_GlyphMode : (UI_ImagesPart("glyph") ? 2 : 0);

    if (onscrn_glyphKeyValid) {
        onscrn_glyphKeyValid = 0;
        R_FontRemember(onscrn_glyphKeyLanguage, (unsigned)onscrn_glyphKeyCode, (const uint8_t *)pTexture,
                                  TextureWidth, TextureHeight);
    }
#endif

    dsdx = onscrn_texel_step(ScaleX);
    dtdy = onscrn_texel_step(ScaleY);
    xl = onscrn_u10_2_round(XPos * g_maskedImageRectangleCoordinateScale);
    xh = onscrn_u10_2_round((XPos + TextureWidth * ScaleX) * g_maskedImageRectangleCoordinateScale);
    yl = onscrn_u10_2_round(YPos * g_maskedImageRectangleCoordinateScale);
    yh = onscrn_u10_2_round((YPos + TextureHeight * ScaleY) * g_maskedImageRectangleCoordinateScale);
#if __SIZEOF_POINTER__ > 4
    /* r_nativeGlyph 1 or 2: the same glyph as one native quad on the guest's rectangle, placed here in the list. Mode 2
     * writes only the tag. Mode 1 writes the guest's commands too and the tag after them. The native draw takes any
     * width (the guest reads one that is not a multiple of 16 at an 8 byte row stride, an old N64 quirk that is erased
     * natively). Every rectangle the colour image holds draws natively (R_GlyphRectDrawable): no guest path draws a
     * declined glyph, so a bound on the edges cut a centred line at the middle of a 480 by 360 match picture.
     * The guest's second texel unit has no tile set here, so its texel is 0 and the colour is the primitive colour alone
     * (another old N64 quirk, not reproduced). The drop shadow and its strength are authentic feel and are kept. */
    /* A glyph whose rectangle has no width or no height (a far away name tag scaled to nothing) covers no pixel, in the
       guest and here, so no commands are written for it. */
    if (glyphMode == 2 && !R_GlyphRectDrawable(xl, yl, xh, yh)) {
        return;
    }
    if (glyphMode != 0 && R_GlyphSubmit && onscrn_glyphColorsSet) {
        R_GlyphSubmitFn glyph;
        glyph.texels = (const u8 *)pTexture;
        glyph.width = TextureWidth;
        glyph.height = TextureHeight;
        glyph.fx = XPos;
        glyph.fy = YPos;
        glyph.fw = (f32)TextureWidth * ScaleX;
        glyph.fh = (f32)TextureHeight * ScaleY;
        glyph.xl = xl;
        glyph.yl = yl;
        glyph.xh = xh;
        glyph.yh = yh;
        glyph.dsdx = dsdx;
        glyph.dtdy = dtdy;
        /* The rectangle is in the colour image's pixels (480 by 360 in a match, the menu grid in a menu). */
        glyph.ref_width = (int32_t)g_hudReferenceViewportWidth;
        glyph.ref_height = (int32_t)g_hudReferenceViewportHeight;
        glyph.prim[0] = onscrn_glyphPrim[0];
        glyph.prim[1] = onscrn_glyphPrim[1];
        glyph.prim[2] = onscrn_glyphPrim[2];
        glyph.env[0] = onscrn_glyphEnv[0];
        glyph.env[1] = onscrn_glyphEnv[1];
        glyph.env[2] = onscrn_glyphEnv[2];
        glyph.env_alpha = onscrn_glyphEnvAlpha;
        nativeId = R_GlyphSubmit(&glyph);
        if (nativeId != 0 && glyphMode == 2) {
            R_QueueDraw(GUEST_GET(g_displayListCursor, Gfx *), nativeId);
            return;
        }
    }
#endif
#line 198
#if __SIZEOF_POINTER__ > 4
    { gDPSetTextureImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 1, GUEST_WORD(u32, pTexture)); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPLoadBlock(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_LOADTILE, 0, 0, (u32)((((((TextureWidth*TextureHeight+3)>>2)-1)<2047?(((TextureWidth*TextureHeight+3)>>2)-1):2047))), (u32)((((1<<11)+(1>(TextureWidth/16)?1:(TextureWidth/16))-1)/(1>(TextureWidth/16)?1:(TextureWidth/16))))); gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)))); gDPSetTile(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_IM_FMT_I, G_IM_SIZ_4b, (u32)(((((TextureWidth>>1)+7)>>3))), 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
#else
#line 178
    { gDPSetTextureImage(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 1, (u32)pTexture); gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_16b, 0, 256, G_TX_LOADTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPLoadSync(g_displayListCursor++); gDPLoadBlock(g_displayListCursor++, G_TX_LOADTILE, 0, 0, (u32)((((((TextureWidth*TextureHeight+3)>>2)-1)<2047?(((TextureWidth*TextureHeight+3)>>2)-1):2047))), (u32)((((1<<11)+(1>(TextureWidth/16)?1:(TextureWidth/16))-1)/(1>(TextureWidth/16)?1:(TextureWidth/16))))); gDPPipeSync(g_displayListCursor++); gDPSetTile(g_displayListCursor++, G_IM_FMT_I, G_IM_SIZ_4b, (u32)(((((TextureWidth>>1)+7)>>3))), 256, G_TX_RENDERTILE, 0, G_TX_WRAP, 0, 0, G_TX_WRAP, 0, 0); gDPSetTileSize(g_displayListCursor++, G_TX_RENDERTILE, 0, 0, (u32)(((TextureWidth-1)<<2)), (u32)(((TextureHeight-1)<<2))); }
#endif
#line 179
#if __SIZEOF_POINTER__ > 4
    { Gfx *g=((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))); gDPTexRect(g, xl, yl, xh, yh, 0); gDPHalf1(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0); gDPHalf2(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), (((u32)((dsdx)) & 0xFFFF) << ((16)))|(((u32)((dtdy)) & 0xFFFF) << ((0)))); }
#else
#line 179
    { Gfx *g=g_displayListCursor++; gDPTexRect(g, xl, yl, xh, yh, 0); gDPHalf1(g_displayListCursor++, 0); gDPHalf2(g_displayListCursor++, (((u32)((dsdx)) & 0xFFFF) << ((16)))|(((u32)((dtdy)) & 0xFFFF) << ((0)))); }
#endif
#if __SIZEOF_POINTER__ > 4
    R_QueueDraw(GUEST_GET(g_displayListCursor, Gfx *), nativeId);
#endif
}

/* 802A8A94_7.CPP */
/* ROM-grounded data: src/g_maskedImageTextureCoordinateScaleWordsUsRev1_OnscreenDrawscaledmaskedimage.c */
const float g_maskedImageTextureCoordinateScaleWordsUsRev1[1] = {
    4.0f,
};
