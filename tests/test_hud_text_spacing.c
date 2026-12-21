/* SPDX-License-Identifier: GPL-3.0-or-later */
/* HUD text spacing: the glyph rectangles Onscrn_DrawTextF emits for the proportional (kerned) font must be even.
 * Every glyph of a string gets the same rectangle extent, every glyph starts at the
 * pen the real Menu_GetGlyphAdvance walks, and centred text is centred on the width the draw really uses. It runs
 * the real measure, advance, glyph and masked rectangle code with strings full of narrow glyphs (I, i, l, f, t, r)
 * at the 4:3 scale and at a widescreen scale, and at fractional start positions. The test knows no string. */
#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/TEXTURE.H"
#include "COMMON/WORLD.H"
#include "GFX/TEXTURE_TILE_TYPES.H"
#include "PORT/SPLIT_TEXT_SCALE.H"
#include "ui/ui_submit.h"
#include <stdint.h>
static int near(float a, float b) { return a - b < 0.0001f && b - a < 0.0001f; }
#include <stdio.h>
#include <string.h>

extern void Onscrn_DrawTextF(void *text, f32 x, f32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY);
extern f32 Menu_GetGlyphAdvance(s32 ch, u8 next_ch, f32 scale, f32 special_advance);

static struct {
    unsigned long long dl_buf[1024];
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
void *g_displayListCursor = dl_buf;
#endif
#undef g_tutorialStatusBars
_Alignas(FontStyle) unsigned char g_tutorialStatusBars[sizeof(FontStyle)];
#define g_tutorialStatusBars STORAGE_VIEW(g_tutorialStatusBars, FontStyle)
s32 g_hudReferenceViewportWidth = 284;
s32 g_hudReferenceViewportHeight = 222;
s32 g_creditsTextDrawingEnabled = 0;
f32 g_maskedImageRectangleCoordinateScale = 4.0f;
f32 g_maskedImageTextureCoordinateScale = 4.0f;
/* The native menu switch is off here and the host draws no overlay text in the list (shim/render/ui_image.h,
 * r_overlay_text.h). */
_Bool UI_ImagesActive(void) { return 0; }
_Bool UI_ImagesPart(const char *name) { (void)name; return 0; }
void R_FontRemember(int language, unsigned code, const u8 *texels, int width, int height) { (void)language; (void)code; (void)texels; (void)width; (void)height; }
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
    float xl, yl, xh, yh;
} TexRect;

static TexRect tiles[64];
static int tile_count;
static u32 last_color;

void UI_DrawFlashTile(const u8 *coverage, int width, int height, float x, float y,
                      const HudCorner *corner, u32 tint, float ref_w, float ref_h) {
    (void)coverage; (void)width; (void)height; (void)x; (void)y;
    (void)corner; (void)tint; (void)ref_w; (void)ref_h;
    (void)fprintf(stderr, "FAIL: text entered the flash drawing path\n");
    __builtin_trap();
}

void UI_DrawTile(const u8 *pixels, const u8 *opacity, int width, int height, float x, float y,
                 float w, float h, u32 rgba, float view_w, float view_h) {
    (void)pixels; (void)opacity; (void)width; (void)height; (void)view_w; (void)view_h;
    last_color = rgba;
    if (tile_count < 64)
        tiles[tile_count++] = (TexRect){x, y, x + w, y + h};
}

static int collect_texrects(TexRect *out, int max_out)
{
    int count = tile_count < max_out ? tile_count : max_out;
    memcpy(out, tiles, (size_t)count * sizeof(*out));
    tile_count = 0;
    return GUEST_GET(g_displayListCursor, void *) == dl_buf ? count : -1;
}

static int failures;
#define CHECK(cond) do { if (!(cond)) { (void)fprintf(stderr, "FAIL %s:%d: %s\n", __func__, __LINE__, #cond); ++failures; } } while (0)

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

/* Left aligned: every glyph has the same extent and starts at the exact pen. */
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
                    const float extent = rects[g].xh - rects[g].xl;
                    const f32 start_error = (f32)rects[g].xl - pen;
                    if (g > 0) CHECK(extent > cell - 0.0001f && extent < cell + 0.0001f);
                    CHECK(start_error <= 0.0001f && start_error >= -0.0001f);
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
            const f32 first_error = (f32)rects[0].xl - (centre - total * 0.5f);
            CHECK(first_error <= 0.0001f && first_error >= -0.0001f);
        }
    }
}

static void test_panel_cells(void)
{
    const int cells[] = {24, 12, 8, 6, 16, 16, 8};
    const float panels[][2] = {{1,1}, {1,0.5f}, {0.5f,1}, {0.5f,0.5f}, {0.5f,0.5f}};
    for (unsigned m = 0; m < sizeof modes / sizeof modes[0]; ++m) {
        for (unsigned p = 0; p < sizeof panels / sizeof panels[0]; ++p) {
            const float u = SplitText_Uniform(panels[p][0], panels[p][1]);
            const float sx = u * modes[m].scale_x;
            for (int font = 0; font < 7; ++font) {
                setup_font();
                g_hudReferenceViewportWidth = modes[m].viewport_width;
                g_creditsTextDrawingEnabled = font;
                ((TextureTileBlock *)fake_glyph.grid.blocks)->width = 32;
                CHECK(OnScreen_GetGlyphWidth() == cells[font]);
                const float centre = (float)modes[m].viewport_width * 0.5f + 0.375f;
                const float cell = (float)cells[font] * sx;
                const float first = centre - (font ? 4.0f : 3.3f) * cell * 0.5f;
                TexRect r[8];
                Onscrn_DrawTextF("IAT1\nM", centre, 12, 255, 1, 1, sx, u);
                CHECK(collect_texrects(r, 8) == 8);
                CHECK(near(r[0].xl, first));
                CHECK(near(r[1].xl, first + (font ? 1 : 0.5f) * cell));
                CHECK(near(r[2].xl, first + (font ? 2 : 1.3f) * cell));
                CHECK(near(r[3].xl, first + (font ? 3 : 2.3f) * cell));
                for (int i = 0; i < 4; ++i) {
                    CHECK(near(r[i].xl, r[i+4].xl));
                    CHECK(near(r[i].xh - r[i].xl, 32 * sx));
                    CHECK(near(r[i].yh - r[i].yl, 24 * u));
                }
            }
        }
    }
    setup_font();
    g_hudReferenceViewportWidth = 284;
    g_creditsTextDrawingEnabled = 1;
    g_fontGlyphLookup['+'] = 43;
    TexRect r[3];
    Onscrn_DrawTextF("I+I", 142, 0, 255, 1, 0, 12, 1);
    CHECK(collect_texrects(r, 3) == 3);
    CHECK(near(r[0].xl, 22) && near(r[1].xl, 136) && near(r[2].xl, 148));
    g_creditsTextDrawingEnabled = 7;
    Onscrn_DrawTextF("I", 142, 0, 255, 0, 0, 1, 1);
    CHECK(collect_texrects(r, 3) == 0);
}

int main(void)
{
    test_panel_cells();
    test_even_spacing();
    test_centred_on_drawn_width();
    if (failures) {
        fprintf(stderr, "test_hud_text_spacing: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_hud_text_spacing: PASS\n");
    return 0;
}
