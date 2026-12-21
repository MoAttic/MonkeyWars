/* SPDX-License-Identifier: GPL-3.0-or-later */
/* HUD text spacing: the glyph rectangles Onscrn_DrawTextF emits for the proportional (kerned) font must be even.
 * Every glyph of a string gets the same rectangle extent, every glyph starts within an eighth of a pixel of the
 * pen the real Menu_GetGlyphAdvance walks, and centred text is centred on the width the draw really uses. It runs
 * the real measure, advance, glyph and masked rectangle code with strings full of narrow glyphs (I, i, l, f, t, r)
 * at the 4:3 scale and at a widescreen scale, and at fractional start positions. The test knows no string. */
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/GFX.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TEXTURE.H"
#include "COMMON/WORLD.H"
#include "GFX/TEXTURE_TILE_TYPES.H"
#include "gbi.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY);
extern f32 Menu_GetGlyphAdvance(s32 ch, u8 next_ch, f32 scale, f32 special_advance);

static struct {
    Gfx dl_buf[1024];
    union {
        TextureTileGrid grid;
        u8 raw[2048];
    } fake_glyph;
    int fake_font_token;
} arena = {
    .fake_font_token = 1,
};
#define dl_buf (arena.dl_buf)
#define fake_glyph (arena.fake_glyph)
#define fake_font_token (arena.fake_font_token)

#if __SIZEOF_POINTER__ > 4
u32 n64c_guest_word(const void *host)
{
    uintptr_t a = (uintptr_t)host, b = (uintptr_t)&arena;
    if (!host) return 0;
    if (a >= b && a < b + sizeof(arena)) return 0x80100000u + (u32)(a - b);
    return (u32)a;
}
void *guest_pointer(u32 word)
{
    if (!word) return NULL;
    if (word >= 0x80100000u && word < 0x80100000u + (u32)sizeof(arena))
        return (void *)((uintptr_t)&arena + (word - 0x80100000u));
    return (void *)(uintptr_t)word;
}
N64cGuestPtr g_displayListCursor;
#else
Gfx *g_displayListCursor = dl_buf;
#endif
#undef g_tutorialStatusBars
_Alignas(FontStyle) unsigned char g_tutorialStatusBars[sizeof(FontStyle)];
#define g_tutorialStatusBars STORAGE_VIEW(g_tutorialStatusBars, FontStyle)
s32 g_hudReferenceViewportWidth = 284;
s32 g_hudReferenceViewportHeight = 222;
s32 g_creditsTextDrawingEnabled = 0;
f32 g_maskedImageRectangleCoordinateScale = 4.0f;
f32 g_maskedImageTextureCoordinateScale = 4.0f;
/* The native glyph draw (renderer/r_glyph.h) is the renderer's: the game units under test only read these two. */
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
u8 g_fontAlternateGlyphLookup[256];
u8 g_fontGlyphLookup[256];
Shared_World g_world;

CacheResourceNode *Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra)
{
    (void)world; (void)id; (void)flags; (void)extra;
    return (CacheResourceNode *)&fake_font_token;
}
void Cache_UnlockResource(void *cache, CacheResourceNode *node) { (void)cache; (void)node; }
void Cache_MarkResourceInUse(s32 heap, struct CacheResourceNode *resource) { (void)heap; (void)resource; }

/* Every glyph is one masked (colour plus opacity) 24 by 24 tile, the size of the kerned font. */
void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag)
{
    (void)handle; (void)index;
    *out = &fake_glyph.grid;
    *tag = 0;
}

typedef struct TexRect {
    int xl, yl, xh, yh;
} TexRect;

static int collect_texrects(TexRect *out, int max_out)
{
    int count = 0;
    Gfx *end = GUEST_GET(g_displayListCursor, Gfx *);
    for (Gfx *p = dl_buf; p < end; ++p) {
        if ((p->words.w0 >> 24) == G_TEXRECT && count < max_out) {
            out[count].xh = (int)((p->words.w0 >> 12) & 0xFFF);
            out[count].yh = (int)(p->words.w0 & 0xFFF);
            out[count].xl = (int)((p->words.w1 >> 12) & 0xFFF);
            out[count].yl = (int)(p->words.w1 & 0xFFF);
            ++count;
        }
    }
    return count;
}

static int failures;
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; } } while (0)

static void setup_font(void)
{
    GUEST_SET(g_displayListCursor, dl_buf);
    memset(&g_tutorialStatusBars, 0, sizeof g_tutorialStatusBars);
    g_tutorialStatusBars.width = 1.0f;
    g_tutorialStatusBars.height = 1.0f;
    for (int i = 0; i < 256; ++i) {
        g_fontGlyphLookup[i] = (u8)(i & 63);
        g_fontAlternateGlyphLookup[i] = (u8)(i & 63);
    }
    memset(&fake_glyph, 0, sizeof fake_glyph);
    fake_glyph.grid.rows = 1;
    fake_glyph.grid.columns = 1;
    ((TextureTileBlock *)fake_glyph.grid.blocks)->width = 24;
    ((TextureTileBlock *)fake_glyph.grid.blocks)->height = 24;
    g_creditsTextDrawingEnabled = 0; /* the kerned font, 24 pixel glyph cells */
}

typedef struct SpacingView {
    const char *name;
    s32 viewport_width;
    f32 scale_x;
} SpacingView;

/* 4:3 draws at the plain scale. Widescreen narrows the glyphs by 3/4 so they keep their shape on the wider screen. */
static const SpacingView modes[] = {
    {"4:3", 284, 1.0f},
    {"16:9", 379, 0.75f},
    {"21:9", 497, 0.5714f},
};
static const f32 starts[] = {40.0f, 40.13f, 40.37f, 40.5f, 41.62f};

/* Narrow glyph pairs on their own, and whole names full of them. Nothing here is checked against a string: every
 * property is computed from the string itself. */
static const char *const strings[] = {
    "Infiltrator", "il", "fi", "lt", "tr", "rI", "It", "ti", "ff", "ilfitr", "Illlitttrrr", "iiiiiiii",
    "Flamethrower", "Mini Gun", "Tek Bow", "Alt Fire",
};

/* Left aligned: every glyph has the same extent and starts within an eighth pixel of the exact pen. */
static void test_even_spacing(void)
{
    for (unsigned m = 0; m < sizeof modes / sizeof modes[0]; ++m) {
        for (unsigned si = 0; si < sizeof starts / sizeof starts[0]; ++si) {
            for (unsigned ti = 0; ti < sizeof strings / sizeof strings[0]; ++ti) {
                const char *text = strings[ti];
                const int len = (int)strlen(text);
                TexRect rects[32];
                f32 pen = starts[si];
                const f32 cell = 24.0f * modes[m].scale_x;
                setup_font();
                g_hudReferenceViewportWidth = modes[m].viewport_width;
                GUEST_SET(g_displayListCursor, dl_buf);
                Onscrn_DrawTextF((void *)text, starts[si], 80.0f, 255, 0, 0, modes[m].scale_x, 1.0f);
                const int n = collect_texrects(rects, 32);
                CHECK(n == len);
                if (n != len) continue;
                for (int g = 0; g < len; ++g) {
                    const int extent = rects[g].xh - rects[g].xl;
                    const f32 start_error = (f32)rects[g].xl / 4.0f - pen;
                    if (g > 0) CHECK(extent == rects[0].xh - rects[0].xl);
                    CHECK(start_error <= 0.1251f && start_error >= -0.1251f);
                    pen += Menu_GetGlyphAdvance((s32)(u8)text[g], (u8)text[g + 1], cell, cell);
                }
            }
        }
    }
}

/* Centred: the text is centred on the width it draws, narrow glyphs and fixed advance glyphs alike. */
static void test_centred_on_drawn_width(void)
{
    static const char *const centred[] = {"Infiltrator", "ilfitr", "A$B~", "Il&li"};
    for (unsigned m = 0; m < sizeof modes / sizeof modes[0]; ++m) {
        for (unsigned ti = 0; ti < sizeof centred / sizeof centred[0]; ++ti) {
            const char *text = centred[ti];
            const int len = (int)strlen(text);
            TexRect rects[16];
            const f32 cell = 24.0f * modes[m].scale_x;
            const f32 centre = (f32)modes[m].viewport_width * 0.5f;
            f32 total = 0.0f;
            for (int g = 0; g < len; ++g) total += Menu_GetGlyphAdvance((s32)(u8)text[g], (u8)text[g + 1], cell, cell);
            setup_font();
            g_hudReferenceViewportWidth = modes[m].viewport_width;
            GUEST_SET(g_displayListCursor, dl_buf);
            Onscrn_DrawTextF((void *)text, centre, 80.0f, 255, 1, 0, modes[m].scale_x, 1.0f);
            CHECK(collect_texrects(rects, 16) == len);
            const f32 first_error = (f32)rects[0].xl / 4.0f - (centre - total * 0.5f);
            CHECK(first_error <= 0.1251f && first_error >= -0.1251f);
        }
    }
}

int main(void)
{
    test_even_spacing();
    test_centred_on_drawn_width();
    if (failures) {
        fprintf(stderr, "test_hud_text_spacing: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_hud_text_spacing: PASS\n");
    return 0;
}
