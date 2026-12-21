/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Verify intro/overlay/menu text preserves U10.2 quarter-pixel
 * precision across consecutive animated frames (no whole-pixel snapping or glyph
 * width jitter) while static integer coordinates match exact N64 U10.2 positions. */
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
extern void Onscrn_DrawText(void *text, s32 x, s32 y, s32 alpha, s32 centred, s32 shadow, f32 scaleX, f32 scaleY);
extern void Rect_EmitTextureRect(s32 left, s32 top, s32 right, s32 bottom, f32 u0, f32 v0, f32 u1, f32 v1);
extern void Rect_EmitTextureRectF(f32 x0, f32 y0, f32 x1, f32 y1, f32 u0, f32 v0, f32 u1, f32 v1);

static struct {
    Gfx dl_buf[1024];
    Texture dummy_bound_image;
    union {
        TextureTileGrid grid;
        u8 raw[256];
    } fake_glyph;
    int fake_font_token;
} arena = {
    .dummy_bound_image = {.width = 16, .height = 16},
    .fake_font_token = 1,
};
#define dl_buf (arena.dl_buf)
#define dummy_bound_image (arena.dummy_bound_image)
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
s32 g_creditsTextDrawingEnabled = 1;
s32 g_frontendCurrentVideoModeIndex = 0;
s32 g_playerWeaponClassMode = 1;
float g_playerMatchCountdownSpriteScale = 0.8f;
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

#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_combineBoundImage;
#else
Texture *g_combineBoundImage = &dummy_bound_image;
#endif
s32 g_combinePipelineSyncPending = 0;
s32 g_combineRenderStateEnabled = 0;
s32 g_combineCachedCombineMode = 0;
s32 g_combineCachedPrimitiveMode = 0;
s32 g_combineCachedRenderMode = 0;
s32 g_combineCachedStateWord = 0;
s32 g_combineLoadedPalette = 0;
s32 g_combineRenderMode = 0;
s32 g_combineTexturedRectangleState = 0;
s32 g_combineRectangleColor = 0;
s32 g_combineTextureTileMode = 0;
s32 g_combineTextureRenderMode = 0;
s32 g_combineTexturingEnabled = 0;
s32 g_combineBoundImageMaskComponent = 0;
s32 g_combineImageRequiresChunks = 0;
s32 g_combineVertexColorMode = 0;
s32 g_combineVertexStateWord = 0;
s32 g_combineVertexColor = 0;
s32 g_combineGradientStateWord = 0;
s32 g_combineGradientMode = 0;
s32 g_combineClipLeft = 0;
s32 g_combineClipTop = 0;
s32 g_combineClipRight = 283;
s32 g_combineClipBottom = 221;
u32 g_combineVertexBuffer[64];
f32 g_combineVertexScale = 1.0f;
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_combineCurrentTexture;
N64cGuestPtr g_combineTexturePointer;
#else
void *g_combineCurrentTexture = NULL;
void *g_combineTexturePointer = NULL;
#endif

void Geometry_SetCombineMode(u32 mode) { (void)mode; }
s32 Geometry_SetModePreset(s32 mode) { (void)mode; return 0; }
void Combine_SetRenderMode(s32 mode) { (void)mode; }
void Combine_SetCombineMode(s32 mode) { (void)mode; }
void Combine_SetPrimitiveVertexMode(s32 mode) { (void)mode; }
void Combine_DrawClippedImageRectangle(f32 x, f32 y, f32 w, f32 h, f32 u0, f32 v0, f32 u1, f32 v1, s32 c)
{
    (void)x; (void)y; (void)w; (void)h; (void)u0; (void)v0; (void)u1; (void)v1; (void)c;
}

f32 Menu_MeasureLine(u8 *text, f32 size, f32 spacing)
{
    (void)spacing;
    return (f32)strlen((const char *)text) * size;
}

f32 Menu_GetGlyphAdvance(u8 ch, u8 next, f32 a, f32 b)
{
    (void)ch; (void)next; (void)b;
    return a;
}

static s32 font_requests[64];
static int font_request_count;
static int hud_text_setups;
static int font_requests_after_setup;

CacheResourceNode *Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra)
{
    (void)world; (void)flags; (void)extra;
    if (font_request_count < 64) font_requests[font_request_count++] = id;
    if (hud_text_setups) ++font_requests_after_setup;
    return (CacheResourceNode *)&fake_font_token;
}

/* The HUD text setup, as the game's: it leaves the style at its plain grey, so a caller must set its own colours. */
void OnScreen_SetupTextRendering(void)
{
    ++hud_text_setups;
    g_creditsTextDrawingEnabled = 0;
    g_tutorialStatusBars.envR = g_tutorialStatusBars.envG = g_tutorialStatusBars.envB = 140;
    g_tutorialStatusBars.primR = g_tutorialStatusBars.primG = g_tutorialStatusBars.primB = 140;
    g_tutorialStatusBars.shadowX = 2;
    g_tutorialStatusBars.shadowY = 2;
}
void OnScreen_LoadTextTileModeOne(void) { g_creditsTextDrawingEnabled = 1; }
void OnScreen_SetTextColors(int er, int eg, int eb, int pr, int pg, int pb)
{
    g_tutorialStatusBars.envR = er; g_tutorialStatusBars.envG = eg; g_tutorialStatusBars.envB = eb;
    g_tutorialStatusBars.primR = pr; g_tutorialStatusBars.primG = pg; g_tutorialStatusBars.primB = pb;
}
void OnScreen_SetTextScale(float x, float y)
{
    g_tutorialStatusBars.width = x;
    g_tutorialStatusBars.height = y;
}
f32 OnScreen_GetGlyphWidth(void) { return 12.0f; }

void Cache_UnlockResource(void *cache, CacheResourceNode *node) { (void)cache; (void)node; }
void Cache_MarkResourceInUse(s32 heap, struct CacheResourceNode *resource) { (void)heap; (void)resource; }

void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag)
{
    (void)handle; (void)index;
    *out = &fake_glyph.grid;
    *tag = 1; /* intensity glyph */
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
    GUEST_SET(g_combineBoundImage, &dummy_bound_image);
    GUEST_SET(g_displayListCursor, dl_buf);
    memset(&g_tutorialStatusBars, 0, sizeof g_tutorialStatusBars);
    g_tutorialStatusBars.width = 1.0f;
    g_tutorialStatusBars.height = 1.0f;
    g_tutorialStatusBars.envR = g_tutorialStatusBars.envG = g_tutorialStatusBars.envB = 255;
    g_tutorialStatusBars.primR = g_tutorialStatusBars.primG = g_tutorialStatusBars.primB = 255;
    for (int i = 0; i < 256; ++i) {
        g_fontGlyphLookup[i] = (u8)(i & 63);
        g_fontAlternateGlyphLookup[i] = (u8)(i & 63);
    }
    memset(&fake_glyph, 0, sizeof fake_glyph);
    fake_glyph.grid.rows = 1;
    fake_glyph.grid.columns = 1;
    ((TextureTileBlock *)fake_glyph.grid.blocks)->width = 12;
    ((TextureTileBlock *)fake_glyph.grid.blocks)->height = 12;
}

/* 1. Subpixel position progression: stepping by 0.25 N64 pixels moves U10.2 by exactly +1 each step
 * with constant glyph width (zero whole-pixel snapping, zero width breathing). */
static void test_subpixel_scroll_and_kerning(void)
{
    int prev_xl = -1, prev_yl = -1;
    for (int step = 0; step < 8; ++step) {
        TexRect rects[8];
        GUEST_SET(g_displayListCursor, dl_buf);
        Onscrn_DrawTextF("AB", 40.0f + 0.25f * (f32)step, 80.0f + 0.25f * (f32)step,
                         255, 0, 0, 0.75f, 0.75f);
        int n = collect_texrects(rects, 8);
        CHECK(n == 2);
        if (n == 2) {
            /* Width of each 12*0.75 = 9.0 px glyph must stay exact (36 U10.2 units) every step. */
            CHECK(rects[0].xh - rects[0].xl == 36);
            CHECK(rects[1].xh - rects[1].xl == 36);
            CHECK(rects[1].xl - rects[0].xl == 36);
            if (prev_xl >= 0) {
                CHECK(rects[0].xl == prev_xl + 1);
                CHECK(rects[0].yl == prev_yl + 1);
            }
            prev_xl = rects[0].xl;
            prev_yl = rects[0].yl;
        }
    }
}

/* 2. Centered scaling intro text: as scale smoothly animates, left/right symmetry stays centered
 * around x = 142.0 within <= 1 U10.2 unit (0.25 N64 px) instead of jumping by 4 U10.2 units. */
static void test_centered_scaling_symmetry(void)
{
    const int center_u10_2 = 142 * 4;
    for (int i = 1; i <= 12; ++i) {
        TexRect rects[16];
        const f32 s = 0.45f + 0.05f * (f32)i;
        GUEST_SET(g_displayListCursor, dl_buf);
        Onscrn_DrawTextF("TUROK", 142.0f, 110.0f, 255, 1, 0, s, s);
        int n = collect_texrects(rects, 16);
        CHECK(n == 5);
        if (n == 5) {
            int mid = (rects[0].xl + rects[4].xh) / 2;
            int err = mid - center_u10_2;
            CHECK(err >= -1 && err <= 1);
            /* Inter-glyph spacing must not hop by more than 1 U10.2 unit across letters. */
            int min_w = rects[0].xh - rects[0].xl, max_w = min_w;
            for (int g = 1; g < 5; ++g) {
                int w = rects[g].xh - rects[g].xl;
                if (w < min_w) min_w = w;
                if (w > max_w) max_w = w;
            }
            CHECK(max_w - min_w <= 1);
        }
    }
}

/* 3. Static arena intro title ("GRIM RETREAT") emits byte-identical U10.2 rects across frames. */
static void test_static_arena_intro_stability(void)
{
    TexRect ref[32];
    GUEST_SET(g_displayListCursor, dl_buf);
    Onscrn_DrawText("GRIM RETREAT", 142, 110, 255, 1, 1, 0.75f, 0.75f);
    int ref_n = collect_texrects(ref, 32);
    CHECK(ref_n == 24); /* 12 shadow + 12 foreground glyphs */
    for (int f = 0; f < 10; ++f) {
        TexRect cur[32];
        GUEST_SET(g_displayListCursor, dl_buf);
        Onscrn_DrawText("GRIM RETREAT", 142, 110, 255, 1, 1, 0.75f, 0.75f);
        int n = collect_texrects(cur, 32);
        CHECK(n == ref_n);
        for (int i = 0; i < 32 && i < n; ++i) {
            CHECK(cur[i].xl == ref[i].xl && cur[i].yl == ref[i].yl &&
                  cur[i].xh == ref[i].xh && cur[i].yh == ref[i].yh);
        }
    }
}

/* 4. Frontend menu widget rect emission: static integer rects match Rect_EmitTextureRect identically,
 * while fractional animating rects preserve exact quarter-pixel U10.2 steps. */
static void test_menu_widget_subpixel_rect(void)
{
    TexRect r_int[2], r_flt[2];
    GUEST_SET(g_displayListCursor, dl_buf);
    Rect_EmitTextureRect(10, 20, 25, 31, 0.0f, 0.0f, 1.0f, 1.0f);
    CHECK(collect_texrects(r_int, 2) == 1);

    GUEST_SET(g_displayListCursor, dl_buf);
    Rect_EmitTextureRectF(10.0f, 20.0f, 26.0f, 32.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    CHECK(collect_texrects(r_flt, 2) == 1);
    CHECK(r_int[0].xl == r_flt[0].xl && r_int[0].yl == r_flt[0].yl &&
          r_int[0].xh == r_flt[0].xh && r_int[0].yh == r_flt[0].yh);

    for (int q = 0; q < 4; ++q) {
        TexRect rq[2];
        GUEST_SET(g_displayListCursor, dl_buf);
        Rect_EmitTextureRectF(10.0f + 0.25f * (f32)q, 20.0f + 0.25f * (f32)q,
                              26.0f + 0.25f * (f32)q, 32.0f + 0.25f * (f32)q,
                              0.0f, 0.0f, 1.0f, 1.0f);
        CHECK(collect_texrects(rq, 2) == 1);
        CHECK(rq[0].xl == 40 + q && rq[0].yl == 80 + q);
        CHECK(rq[0].xh == 104 + q && rq[0].yh == 128 + q);
    }
}

/* 4b. A rect partly left of and above the screen is clipped there, not moved: the visible part starts at the screen
 * edge with the texture coordinate of that point, and the step is the whole rect's. A rect wholly off the screen
 * emits nothing. */
static void test_rect_clips_negative_edges(void)
{
    TexRect r[2];
    GUEST_SET(g_displayListCursor, dl_buf);
    /* 16 x 8 pixels over the whole 16 x 16 texture, a quarter of each span off the screen. */
    Rect_EmitTextureRectF(-4.0f, -2.0f, 12.0f, 6.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    CHECK(collect_texrects(r, 2) == 1);
    CHECK(r[0].xl == 0 && r[0].yl == 0 && r[0].xh == 48 && r[0].yh == 24);
    const Gfx *half1 = dl_buf + 1, *half2 = dl_buf + 2;
    /* S and T start a quarter into the texture (0.25 * (16 << 10) >> 5 = 128). */
    CHECK((half1->words.w1 >> 16) == 128u && (half1->words.w1 & 0xFFFFu) == 128u);
    /* One texel per pixel across (1024 in 5.10) and two down (2048), as for the unclipped rect. */
    CHECK((half2->words.w1 >> 16) == 1024u && (half2->words.w1 & 0xFFFFu) == 2048u);

    GUEST_SET(g_displayListCursor, dl_buf);
    Rect_EmitTextureRectF(-20.0f, 4.0f, -4.0f, 12.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    CHECK(collect_texrects(r, 2) == 0);
}

extern void Onscrn_DrawFrameRate(s32 rate, f32 screenWidth, f32 screenHeight, s32 alpha);
extern void Onscrn_FrameRateLayout(s32 rate, f32 screenWidth, f32 screenHeight, f32 *box);

static int sprite_number_calls;
static s32 sprite_number_value;
static f32 sprite_number_x, sprite_number_y, sprite_number_size, sprite_number_scale_y;
static s32 sprite_number_right_align;

void OnScreen_DrawSpriteNumber(s32 value, f32 x, f32 y, f32 size, f32 scaleY, s32 scaled, s32 rightAlign, s32 minDigits)
{
    (void)scaled; (void)minDigits;
    ++sprite_number_calls;
    sprite_number_value = value;
    sprite_number_x = x; sprite_number_y = y; sprite_number_size = size; sprite_number_scale_y = scaleY;
    sprite_number_right_align = rightAlign;
}

static int count_env_colors(u32 rgb, int alpha)
{
    int count = 0;
    Gfx *end = GUEST_GET(g_displayListCursor, Gfx *);
    for (Gfx *p = dl_buf; p < end; ++p)
        if ((p->words.w0 >> 24) == G_SETENVCOLOR && p->words.w1 == ((rgb << 8) | (u32)alpha)) ++count;
    return count;
}

static int near_f32(f32 a, f32 b)
{
    f32 d = a - b;
    return d > -1e-4f && d < 1e-4f;
}

/* 5. The frame counter draws a compact "N FPS" HUD text label in the top left safe corner using HUD text
 * tile mode 1 (resource 1) with shadow, and emits nothing for negative rates. */
static void test_frame_rate_uses_hud_text_path(void)
{
    TexRect rects[32];
    setup_font();
    font_request_count = hud_text_setups = font_requests_after_setup = 0;
    sprite_number_calls = 0;
    g_playerWeaponClassMode = 1;
    g_frontendCurrentVideoModeIndex = 0;
    GUEST_SET(g_displayListCursor, dl_buf);
    Onscrn_DrawFrameRate(-1, 1280.0f, 720.0f, 255);
    CHECK(collect_texrects(rects, 32) == 0 && hud_text_setups == 0 && sprite_number_calls == 0);

    GUEST_SET(g_displayListCursor, dl_buf);
    Onscrn_DrawFrameRate(60, 1280.0f, 720.0f, 255);
    /* "60 FPS" has 6 chars (5 visible non-space glyphs if space is blank or 6 glyphs in fake lookup), drawn twice (shadow + fill). */
    CHECK(collect_texrects(rects, 32) > 0);
    CHECK(sprite_number_calls == 0);
    CHECK(hud_text_setups == 1 && font_request_count == 2 && font_requests_after_setup == 2);
    CHECK(font_requests[0] == 1 && font_requests[1] == 1);
    CHECK(count_env_colors(0xFFFFC8, 255) >= 1);
}

/* 6. The frame counter lies fully inside the top left quadrant (inside the 3/8 widescreen left-anchor zone)
 * and inside the title safe area (3 percent from left and top edges), at 720p and 1080p, for every rate width. */
static void test_frame_rate_inside_frame(void)
{
    static const int sizes[2][2] = { { 1280, 720 }, { 1920, 1080 } };
    static const int rates[4] = { 0, 11, 60, 9999 };
    g_playerWeaponClassMode = 1;
    g_frontendCurrentVideoModeIndex = 1;
    for (int s = 0; s < 2; ++s) {
        const f32 w = (f32)sizes[s][0], h = (f32)sizes[s][1];
        for (int r = 0; r < 4; ++r) {
            f32 box[4];
            char expected[16];
            snprintf(expected, sizeof(expected), "%d FPS", rates[r] > 9999 ? 9999 : rates[r]);
            Onscrn_FrameRateLayout(rates[r], w, h, box);
            CHECK(box[0] >= w * 0.03f && (box[0] + box[2]) * 0.5f < w * (3.0f / 8.0f));
            CHECK(box[1] >= h * 0.03f && box[3] < h * 0.25f);
            CHECK(box[0] < box[2] && box[1] < box[3]);
            const f32 expected_w = (f32)strlen(expected) * 12.0f * (w / 284.0f) * (7.0f / 12.0f);
            CHECK(near_f32(box[2] - box[0], expected_w));
            CHECK(near_f32(box[0], w * 0.04f) && near_f32(box[1], h * 0.04f));
        }
        TexRect rects[32];
        setup_font();
        font_request_count = hud_text_setups = 0;
        GUEST_SET(g_displayListCursor, dl_buf);
        Onscrn_DrawFrameRate(9999, w, h, 255);
        CHECK(collect_texrects(rects, 32) > 0 && hud_text_setups == 1 && font_request_count == 2);
        CHECK(sprite_number_calls == 0);
    }
    g_frontendCurrentVideoModeIndex = 0;
}

/* 7. Across low-res 1P, hi-res 1P, and split-screen modes, the FPS label height stays compact (60 percent of
 * Player_DrawMatchCountdown height) and sits cleanly in the top left corner. */
static void test_frame_rate_caption_gap(void)
{
    static const struct {
        s32 weapon_mode;
        s32 video_mode;
        f32 w, h;
    } cases[3] = {
        { 1, 0, 284.0f, 222.0f },
        { 1, 1, 640.0f, 480.0f },
        { 2, 0, 480.0f, 360.0f },
    };
    for (int c = 0; c < 3; ++c) {
        f32 box[4];
        g_playerWeaponClassMode = cases[c].weapon_mode;
        g_frontendCurrentVideoModeIndex = cases[c].video_mode;
        Onscrn_FrameRateLayout(60, cases[c].w, cases[c].h, box);
        const f32 timer_h = 14.0f * cases[c].h / 222.0f;
        CHECK(near_f32(box[3] - box[1], 12.0f * (cases[c].h / 222.0f) * (7.0f / 12.0f)));
        CHECK((box[3] - box[1]) < timer_h * 0.75f);
        TexRect rects[32];
        setup_font();
        font_request_count = hud_text_setups = 0;
        GUEST_SET(g_displayListCursor, dl_buf);
        Onscrn_DrawFrameRate(60, cases[c].w, cases[c].h, 255);
        CHECK(collect_texrects(rects, 32) > 0 && hud_text_setups == 1 && font_request_count == 2);
        CHECK(sprite_number_calls == 0);
    }
    g_playerWeaponClassMode = 1;
    g_frontendCurrentVideoModeIndex = 0;
}

int main(void)
{
    setup_font();
    test_frame_rate_uses_hud_text_path();
    test_frame_rate_inside_frame();
    test_frame_rate_caption_gap();
    setup_font();
    test_subpixel_scroll_and_kerning();
    test_centered_scaling_symmetry();
    test_static_arena_intro_stability();
    test_menu_widget_subpixel_rect();
    test_rect_clips_negative_edges();
    if (failures) {
        fprintf(stderr, "test_intro_text_subpixel: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_intro_text_subpixel: PASS\n");
    return 0;
}
