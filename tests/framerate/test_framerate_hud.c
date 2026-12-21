/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify Onscrn_FrameRateLayout and
 * Onscrn_DrawFrameRate place a compact "N FPS" counter in the top left corner of the whole screen (avoiding the bottom
 * right Frag Tag monkey and CTF flag icons), smaller than the match timer. The layout comes from the screen size and
 * the HUD reference size alone: it is the same whatever the video mode or weapon class, and reads no view. */
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GFX.H"
#include "gbi.h"
#include "../test_check.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "PORT/FRAME_RATE_HUD.H"

static Gfx dl_buf[256];
#if __SIZEOF_POINTER__ > 4
u32 n64c_guest_word(const void *host) {
    uintptr_t a = (uintptr_t)host, b = (uintptr_t)dl_buf;
    if (!host) return 0;
    if (a >= b && a < b + sizeof(dl_buf)) return 0x80100000u + (u32)(a - b);
    return (u32)a;
}
void *guest_pointer(u32 word) {
    if (!word) return NULL;
    if (word >= 0x80100000u && word < 0x80100000u + (u32)sizeof(dl_buf))
        return (void *)((uintptr_t)dl_buf + (word - 0x80100000u));
    return (void *)(uintptr_t)word;
}
N64cGuestPtr g_displayListCursor;
#else
Gfx *g_displayListCursor = dl_buf;
#endif

#undef g_tutorialStatusBars
_Alignas(FontStyle) unsigned char g_tutorialStatusBars[sizeof(FontStyle)];
#define g_tutorialStatusBars STORAGE_VIEW(g_tutorialStatusBars, FontStyle)
s32 g_hudReferenceViewportWidth = 640;
s32 g_creditsTextDrawingEnabled = 0;
s32 g_frontendCurrentVideoModeIndex = 1;
f32 g_maskedImageRectangleCoordinateScale = 4.0f;
f32 g_maskedImageTextureCoordinateScale = 4.0f;
/* The native glyph draw (renderer/r_glyph.h) is the renderer's: the game unit under test only reads these two. */
int R_GlyphMode;
uint64_t (*R_GlyphSubmit)(const void *glyph);
int R_GlyphNativeDraws(void) { return 0; }
/* The native menu switch is off here and the host draws no overlay text in the list (shim/render/ui_image.h,
 * r_overlay_text.h). */
_Bool UI_ImagesActive(void) { return 0; }
_Bool UI_ImagesPart(const char *name) { (void)name; return 0; }
void R_FontRemember(int language, unsigned code, const u8 *texels, int width, int height) { (void)language; (void)code; (void)texels; (void)width; (void)height; }
u8 *UI_ImageComposeMasked(const u8 *colors, const u8 *opacity, int width, int height) { (void)colors; (void)opacity; (void)width; (void)height; return 0; }
uint32_t UI_ImageEnvColor(int r, int g, int b, int a) { (void)r; (void)g; (void)b; (void)a; return 0xFFFFFFFFu; }
_Bool UI_ImagePacket(const void *image, unsigned int words[8]) { (void)image; (void)words; return 0; }
void R_QueueDraw(const void *at, uint64_t id) { (void)at; (void)id; }
void R_QueueTexrectWords(const void *at, const unsigned int words[8]) { (void)at; (void)words; }
_Bool R_OverlayTextWanted(void) { return 0; }
__SIZE_TYPE__ R_OverlayTextGet(char *buf, __SIZE_TYPE__ cap, int *selected, int *scale) { (void)buf; (void)cap; (void)selected; (void)scale; return 0; }
void SetN64_DrawColorRectangle(void *unused, u8 *color, s32 left, s32 top, s32 right, s32 bottom) { (void)unused; (void)color; (void)left; (void)top; (void)right; (void)bottom; }
void *ESmem_AllocateFrameHeapHigh(s32 size) { (void)size; return 0; }

static int text_setup_calls;
static int tile_mode_one_calls;
static int text_glyph_calls;
static int shadow_draws;
static int fill_draws;
static char last_text[32];
static f32 last_x, last_y, last_w, last_h;
static s32 last_alpha, last_lang;

f32 Menu_MeasureLine(u8 *text, f32 size, f32 spacing) {
    (void)text; (void)size; (void)spacing;
    return 0.0f;
}
void OnScreen_SetupTextRendering(void) {
    ++text_setup_calls;
    g_creditsTextDrawingEnabled = 0;
}
void OnScreen_LoadTextTileModeOne(void) {
    ++tile_mode_one_calls;
    g_creditsTextDrawingEnabled = 1;
}
void OnScreen_SetTextColors(s32 er, s32 eg, s32 eb, s32 pr, s32 pg, s32 pb) {
    g_tutorialStatusBars.envR = (u8)er;
    g_tutorialStatusBars.envG = (u8)eg;
    g_tutorialStatusBars.envB = (u8)eb;
    g_tutorialStatusBars.primR = (u8)pr;
    g_tutorialStatusBars.primG = (u8)pg;
    g_tutorialStatusBars.primB = (u8)pb;
}
void OnScreen_SetTextScale(f32 sx, f32 sy) {
    g_tutorialStatusBars.width = sx;
    g_tutorialStatusBars.height = sy;
}
void OnScreen_DrawTextGlyphs(u8 *text, f32 x, f32 y, f32 w, f32 h, s32 shadow, s32 alpha, s32 lang) {
    ++text_glyph_calls;
    if (shadow) {
        ++shadow_draws;
    } else {
        ++fill_draws;
        snprintf(last_text, sizeof(last_text), "%s", (const char *)text);
        last_x = x;
        last_y = y;
        last_w = w;
        last_h = h;
        last_alpha = alpha;
        last_lang = lang;
    }
}
void Geometry_SetCombineMode(u32 mode) { (void)mode; }
s32 Geometry_SetModePreset(s32 tailEnum) { (void)tailEnum; return 0; }

static void reset_capture(void) {
    text_setup_calls = 0;
    tile_mode_one_calls = 0;
    text_glyph_calls = 0;
    shadow_draws = 0;
    fill_draws = 0;
    last_text[0] = '\0';
    last_x = last_y = last_w = last_h = 0.0f;
    last_alpha = last_lang = -1;
    GUEST_SET(g_displayListCursor, dl_buf);
}

static int near_f32(f32 a, f32 b) { return fabsf(a - b) < 1e-4f; }

int main(void) {
    /* Negative rate emits nothing. */
    reset_capture();
    Onscrn_DrawFrameRate(-1, 640.0f, 480.0f, 255);
    Test_Check(text_glyph_calls == 0 && text_setup_calls == 0, "negative rate draws nothing");

    /* Top left corner of the whole screen, smaller than the match timer, "N FPS" label, for every screen size. */
    static const struct { f32 w, h; } screens[4] = {
        { 284.0f, 222.0f }, { 480.0f, 360.0f }, { 640.0f, 480.0f }, { 1920.0f, 1080.0f },
    };
    static const s32 rates[5] = { 0, 11, 60, 144, 12000 };

    for (size_t m = 0; m < sizeof(screens) / sizeof(screens[0]); ++m) {
        for (size_t r = 0; r < sizeof(rates) / sizeof(rates[0]); ++r) {
            f32 box[4] = { 0 }, other[4] = { 0 };
            char expected_label[32];
            const s32 clamped = rates[r] > 9999 ? 9999 : rates[r];
            snprintf(expected_label, sizeof(expected_label), "%d FPS", clamped);
            /* The HUD reference scale of the screen, the glyph taken to 7 reference pixels (of 12). */
            const f32 draw_sx = screens[m].w / 284.0f * (7.0f / 12.0f);
            const f32 draw_sy = screens[m].h / 222.0f * (7.0f / 12.0f);
            const f32 timer_h = 14.0f * screens[m].h / 222.0f;
            const f32 expected_w = (f32)strlen(expected_label) * 12.0f * draw_sx;
            const f32 expected_h = 12.0f * draw_sy;

            Onscrn_FrameRateLayout(rates[r], screens[m].w, screens[m].h, box);
            Test_Check(near_f32(box[0], screens[m].w * 0.04f), "top left x safe inset");
            Test_Check(near_f32(box[1], screens[m].h * 0.04f), "top left y safe inset");
            Test_Check(near_f32(box[2] - box[0], expected_w), "box width matches N FPS label");
            Test_Check(near_f32(box[3] - box[1], expected_h), "box height matches compact scale");
            Test_Check((box[3] - box[1]) < timer_h * 0.75f, "FPS counter smaller than match timer");
            Test_Check(box[2] < screens[m].w * (3.0f / 8.0f), "the counter stays in the top left corner");
            Test_Check(box[3] < screens[m].h * 0.25f,
                       "vertical bounds sit in top left safe area clearing bottom right monkey icon");

            /* Nothing else decides the layout: the video mode leaves it as it was. */
            g_frontendCurrentVideoModeIndex = 1 - g_frontendCurrentVideoModeIndex;
            Onscrn_FrameRateLayout(rates[r], screens[m].w, screens[m].h, other);
            Test_Check(memcmp(box, other, sizeof box) == 0, "the layout does not depend on the video mode");

            g_creditsTextDrawingEnabled = 0;
            g_tutorialStatusBars.width = 3.5f;
            reset_capture();
            Onscrn_DrawFrameRate(rates[r], screens[m].w, screens[m].h, 255);
            Test_Check(text_setup_calls == 1 && tile_mode_one_calls == 1, "sets up tile mode 1 text");
            Test_Check(shadow_draws == 1 && fill_draws == 1, "draws shadowed N FPS label");
            Test_Check(strcmp(last_text, expected_label) == 0, "formats rate as N FPS");
            Test_Check(near_f32(last_x, box[0]) && near_f32(last_y, box[1]), "drawn at top left box origin");
            Test_Check(near_f32(last_w, draw_sx) && near_f32(last_h, draw_sy), "drawn at compact scale");
            Test_Check(last_alpha == 255 && last_lang == 1, "uses alpha and tile mode 1");
            Test_Check(g_creditsTextDrawingEnabled == 0 && near_f32(g_tutorialStatusBars.width, 3.5f),
                       "restores global text style state");
        }
    }
    puts("framerate_hud: top left layout from the screen size, compact scale, and N FPS label verified");
    return 0;
}
