/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <assert.h>
#include <string.h>

#include "COMMON/DISPLAY.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/GFX.H"
#include "COMMON/LONE/FRONTEND_VIEWPORT_WIDTH.H"
#include "COMMON/RECTANGLE_DRAW.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/WIDGET_DRAWTEXTWIDGET.H"
#include "TRIAL_MAP_OPACITY.h"
#include "ui/n64c_hud.h"
#include "ui/n64c_prompt_marks.h"
#include "FRONTEND/PAKMENU.H"
#include "PORT/NATIVE_OPTIONS.H"
#include "ui/n64c_menu_pointer.h"
#include "ui/n64c_pak_part.h"
#include "ui/n64c_prompt.h"

enum { VISIBLE = 8, FOCUSED = 0x40, DISABLED = 0x100 };

BatchRec g_textBatches[16];
GlyphBuffer *g_textGlyphBuffer;
s32 g_textBatchFontId, g_textBatchStyle, g_textBatchCount;
s32 g_textGlyphSpacing, g_textLineHeight, g_textVerticalOffset;
s32 g_textClipTop, g_textClipRight, g_textClipBottom;
s32 g_frontendViewportWidth = 320, g_frontendViewportHeight = 240;
s32 g_widgetTextBatchMode, g_frontendRenderStateInitialized;
struct CacheResourceBlockView g_frontendClipBounds;
Gfx *g_displayListCursor;
Frame *g_currentTaskFrame;
static f32 gradX, gradY, gradW, gradH;
static s32 gradDrawCount;
enum { GRAD_RECORDS = 128 };
static f32 gradRectX[GRAD_RECORDS], gradRectY[GRAD_RECORDS], gradRectW[GRAD_RECORDS], gradRectH[GRAD_RECORDS];
static u32 gradColors[GRAD_RECORDS], gradBottomColors[GRAD_RECORDS], gradCorners[GRAD_RECORDS][4];
static int gradClipWhole[GRAD_RECORDS]; /* the gradient drew under the whole viewport clip */
static f32 imgRectY, imgRectH;
struct PakMenuController *g_pakProfileScreenState;
static Frame taskFrame;
static Gfx taskCmds[4];
static int fullWideCount;
static int menuFontCount;
static int edgeCalls, edgeSide, edgeX, edgeAlpha;

static GlyphBuffer font;
static TextSprite queued[2];
static s32 drawnFont, drawnStyle, drawCount;
static u32 drawnColor;

extern s32 Widget_ComputeWidgetBounds(struct CacheResourceBlockView *, struct CacheResourceBlockView *,
                                     WidgetLayout *, sm_dldc *);
extern void Widget_DrawGradientWidget(WidgetLayout *widget, sm_dldc args);

/* With clipTracking set the clip is a real state: a panel group may narrow it to its own box, and every gradient
 * records the clip it drew under. Without it the clip is always the whole viewport. */
static int clipTracking, clipSet;
static s32 clipNow[4];

void N64Eng_GetClipBounds(s32 *left, s32 *top, s32 *right, s32 *bottom) {
    if (clipTracking && clipSet) {
        *left = clipNow[0]; *top = clipNow[1]; *right = clipNow[2]; *bottom = clipNow[3];
        return;
    }
    *left = *top = 0;
    *right = g_frontendViewportWidth;
    *bottom = g_frontendViewportHeight;
}

void N64Eng_SetClipBounds(u32 left, u32 top, u32 right, u32 bottom) {
    if (clipTracking) {
        clipNow[0] = (s32)left; clipNow[1] = (s32)top; clipNow[2] = (s32)right; clipNow[3] = (s32)bottom;
        clipSet = 1;
        return;
    }
    assert(left == 0 && top == 0);
    assert(right <= (u32)g_frontendViewportWidth && bottom <= (u32)g_frontendViewportHeight);
}

GlyphBuffer *Node_GetGlyphBuffer(s32 id) {
    assert(id == 0);
    return &font;
}

short Node_GetFontBitmapCount(s32 id) {
    assert(id == 0);
    return 4;
}

short Node_GetFontLetterSpacing(s32 id) { return (short)id; }
short Node_GetFontMetricAtA(s32 id) { return (short)id; }
short Node_GetFontMetricAtC(s32 id) { return 8 + (short)id; }

char *Node_GetStringByIndex(s32 id) {
    assert(id == 1);
    return "A";
}

s32 XPlus_StringLength(u8 *text) {
    assert(text[0] == 'A' && text[1] == 0);
    return 1;
}

void *ESmem_AllocateFrameHeapHigh(s32 size) {
    assert(size == sizeof queued[0]);
    return queued;
}

void XPlus_SortArray(char *array, s32 count, s32 size, s32 (*compare)(char *, char *)) {
    assert(array == (char *)queued && count == 1 && size == sizeof queued[0] && compare);
}

s32 Node_CompareRecordShortValuesRomEntry(char *a, char *b) { return a != b; }

void Combine_ConfigurePrimitiveRenderFlags(s32 flags) { assert(flags == 0x53333 || flags == 0x53533); }
void Combine_BindImageTexture(void *texture) {
    assert(texture == (void *)1 || texture == 0);
    if (texture && g_displayListCursor) {
        g_displayListCursor++;
    }
}
s32 Node_GetImageTexture(s32 id, s32 mode) { (void)id; (void)mode; return 1; }

void *Node_GetBankTileTexture(u8 glyph, s32 fontId, s32 style) {
    assert(glyph == 'A' - 32);
    drawnFont = fontId;
    drawnStyle = style;
    return (void *)1;
}

void Rect_DrawRect(f32 x, f32 y, f32 depth, f32 width, f32 height, u32 color) {
    if (depth == 0.0f) {
        imgRectY = y; imgRectH = height;
        return;
    }
    assert(x == 1 && y == 2 && depth == 10 && width == 6 && height == 8);
    drawCount++;
    drawnColor = color;
}

void Rect_DrawGradientRectangle(f32 x, f32 y, s32 z, f32 width, f32 height, s32 c0, s32 c1, s32 c2, s32 c3) {
    (void)z; (void)c0; (void)c1; (void)c2; (void)c3;
    if (gradDrawCount < GRAD_RECORDS) {
        s32 l, t, r, b;
        N64Eng_GetClipBounds(&l, &t, &r, &b);
        gradRectX[gradDrawCount] = x;
        gradRectY[gradDrawCount] = y;
        gradRectW[gradDrawCount] = width;
        gradRectH[gradDrawCount] = height;
        gradColors[gradDrawCount] = (u32)c0;
        gradBottomColors[gradDrawCount] = (u32)c2;
        gradCorners[gradDrawCount][0] = (u32)c0;
        gradCorners[gradDrawCount][1] = (u32)c1;
        gradCorners[gradDrawCount][2] = (u32)c2;
        gradCorners[gradDrawCount][3] = (u32)c3;
        gradClipWhole[gradDrawCount] = l == 0 && t == 0 && r == g_frontendViewportWidth && b == g_frontendViewportHeight;
    }
    gradX = x; gradY = y; gradW = width; gradH = height;
    gradDrawCount++;
}

static const void *lastItemFirst;
static unsigned lastItemPak;
void n64c_native_menu_item(const void *first, const void *last, const void *widget, unsigned part, unsigned pak) {
    (void)widget; /* the selected choice's draws carry no widget (the rows share it) */
    lastItemFirst = first;
    lastItemPak = pak;
    assert(first == last && (part == 0 || part == 1 || part == 2 + 'A' - 32));
    if (!g_pakProfileScreenState) assert(pak == 0);
}

static int artCalls, artImage, artTop, artBottom, artAlpha;
static const void *lastArtFirst;
void n64c_native_menu_art(const void *first, const void *last, int image, int top, int bottom, int left, int right,
                       int alpha) {
    (void)last; (void)left; (void)right;
    artCalls++;
    lastArtFirst = first;
    artImage = image;
    artTop = top;
    artBottom = bottom;
    artAlpha = alpha;
}

static int cursorCalls, cursorX, cursorY;
void n64c_native_menu_cursor(int x, int y) {
    cursorCalls++;
    cursorX = x;
    cursorY = y;
}

void n64c_native_full_wide_range(const void *root, const void *begin, const void *end) {
    (void)root; (void)begin; (void)end;
    fullWideCount++;
}

void n64c_native_menu_font_range(const void *root, const void *begin, const void *end) {
    (void)root; (void)begin; (void)end;
    menuFontCount++;
}

int n64c_input_player_prompt_cap(int port, int glyph, N64cSteelCap *out, N64cPromptNoun *noun) {
    (void)port; (void)glyph; (void)out; (void)noun;
    return 0;
}

void n64c_native_menu_frame_edge(int right_side, int native_x, int alpha) {
    edgeCalls++;
    edgeSide = right_side;
    edgeX = native_x;
    edgeAlpha = alpha;
}

static WidgetLayout layout(u8 alpha, u16 flags) {
    return (WidgetLayout){.alpha = alpha, .flags = VISIBLE | flags, .x = 1, .y = 2,
                          .width = 12, .height = 10, .scaleX = 1, .scaleY = 1};
}

static void paint_color(u16 flags, u8 pageAlpha, u8 expectedAlpha, u32 expectedRgb, s32 expectedStyle) {
    union { WidgetLayout layout; TextWidget text; } widget = {.layout = layout(255, 0)};
    widget.text.style = 0;
    widget.text.styleAlt = 1;
    widget.text.styleSelected = 2;
    widget.text.stringId = 1;
    drawCount = 0;
    sm_dldc args = {.alpha = pageAlpha, .flags = flags, .XScale = 1, .YScale = 1};
    Widget_DrawTextWidget(&widget.text, args);
    Widget_FlushTextBatches();
    if (expectedAlpha == 0) {
        assert(drawCount == 0);
        return;
    }
    assert(drawCount == 1 && drawnFont == 0 && drawnStyle == expectedStyle);
    assert(drawnColor == (((u32)expectedAlpha << 24) | expectedRgb));
}

static void paint(u16 flags, u8 pageAlpha, u8 expectedAlpha, s32 expectedStyle) {
    paint_color(flags, pageAlpha, expectedAlpha, 0xFFFFFFu, expectedStyle);
}

static void verify_map_alpha(u8 localAlpha, u8 pageAlpha, u8 expected) {
    WidgetLayout node = layout(localAlpha, 0);
    struct CacheResourceBlockView draw, hit;
    sm_dldc args = {.alpha = pageAlpha, .XScale = 1, .YScale = 1};
    assert(Widget_ComputeWidgetBounds(&draw, &hit, &node, &args) == (expected != 0));
    assert(args.alpha == expected);
}

#include "FRONTEND/FRONTEND_OPENRESOURCEARCHIVE.H"

static int enhancedMenus;
static int pauseRoot;
static int solidBackdrop;
int n64c_enhanced_menus(void) { return enhancedMenus; }
int n64c_menu_pause_root(void) { return pauseRoot; }
int n64c_menu_title_rock_backdrop(void) { return 0; }
int n64c_menu_solid_backdrop(void) { return solidBackdrop; }
int n64c_menu_in_pause(void) { return 0; }
int n64c_menu_rock_backdrop(void) { return 0; }
/* No string of these tests is marked, and none is out of its text. */
int n64c_frontend_mark(int string_id, N64cPromptMark *out) { (void)string_id; (void)out; return 0; }
long long n64c_boot_missing(const char *symbol) { (void)symbol; return 0; }
struct Tree *Node_FindWidgetPredecessor(struct Tree *node, s32 id) { (void)node; (void)id; return 0; }

/* What Widget_DrawWidget reaches beyond the widgets under test: nothing draws, and no pointer is over a widget. */
void Widget_DrawVisibleSiblings(void *first, sm_dldc args) { (void)first; (void)args; }
s32 Menu_GetElementHandlerFlags(s32 type) { (void)type; return 0; }
s32 Menu_PointerDrawPoint(float *x, float *y) { (void)x; (void)y; return 0; }
float n64c_menu_pointer_pak_extend_get(void) { return 0.0f; }
float n64c_menu_wide_pak_extend_get(void) { return 0.0f; }
void Menu_PointerDrawHit(void *element, float across, float left, float width) { (void)element; (void)across; (void)left; (void)width; }
int n64c_menu_pointer_hit(float x, float y, N64cMenuRect widget, N64cMenuRect clip, float *across) {
    (void)x; (void)y; (void)widget; (void)clip; (void)across;
    return 0;
}
void N64Eng_ResetRenderState(void) {}
void N64Eng_RenderNoop(void) {}
s32 Smos_InvokeWidgetCallback(void *widget, sm_dldc args) { (void)widget; (void)args; return 0; }

static void verify_wrapped_row(u16 flags, int enhanced, u8 expectedWrapperAlpha) {
    union { struct Tree tree; WidgetLayout layout; } row = {.layout = layout(128, flags)};
    union { struct Tree tree; WidgetLayout layout; } wrapper = {.layout = row.layout};
    struct Tree parent = {.child = &row.tree};
    row.tree.parent = &parent;
    enhancedMenus = enhanced;
    Node_WrapNodeInParent(&row.tree, &wrapper.tree);
    assert(parent.child == &wrapper.tree && wrapper.tree.child == &row.tree);
    assert(wrapper.layout.alpha == expectedWrapperAlpha && row.layout.alpha == 128);
}

#include "PORT/DISABLED_TEXT.H"
extern void Node_BuildDisabledGlyphPalette(u8 *out, const u8 *palettes, s32 count, s32 stride, s32 colors,
                                           s32 enhanced);

static void verify_palette(void) {
    assert(DISABLED_TEXT_TINT_ORIGINAL.red == 28 && DISABLED_TEXT_TINT_ORIGINAL.green == 27 &&
           DISABLED_TEXT_TINT_ORIGINAL.blue == 25);
    /* Big-endian RGBA5551. The foreground varies with the archive style. */
    const u8 palettes[] = {0xFF, 0xFE, 0x20, 0x81, 0x60, 0x01, 0, 0,
                           0xFF, 0xFE, 0x20, 0x81, 0xFD, 0x01, 0, 0};
    u8 palette[6];
    Node_BuildDisabledGlyphPalette(palette, palettes, 2, 8, 3, 0);
    assert(((u16)palette[4] << 8 | palette[5]) == 0xE6F3);
    Node_BuildDisabledGlyphPalette(palette, palettes, 2, 8, 3, 1);
    assert(palette[0] == 0 && palette[1] == 0);
    assert(palette[2] < palette[4] && (palette[3] & 1) == 1);
    /* Peak Enhanced ink is cool silver in RGBA5551. */
    assert(((u16)palette[4] << 8 | palette[5]) ==
           ((DISABLED_TEXT_TINT_ENHANCED.red << 11) | (DISABLED_TEXT_TINT_ENHANCED.green << 6) |
            (DISABLED_TEXT_TINT_ENHANCED.blue << 1) | 1));
}

#include "ui/n64c_panel_shadow.h"

/* The Main Menu's floating box: 156 x 104 menu pixels centred in the 284 x 222 frame. */
enum { BOX_L = 64, BOX_T = 59, BOX_W = 156, BOX_H = 104, BOX_R = BOX_L + BOX_W, BOX_B = BOX_T + BOX_H };
enum {
    SHADOW_R = N64C_PANEL_SHADOW_RADIUS,
    SHADOW_D = N64C_PANEL_SHADOW_DROP,
    SHADOW_O = N64C_PANEL_SHADOW_OFFSET,
    SHADOW_PEAK = N64C_PANEL_SHADOW_PEAK
};

static int overlaps(f32 ax, f32 ay, f32 aw, f32 ah, f32 bx, f32 by, f32 bw, f32 bh) {
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

static int near_px(f32 a, f32 b) {
    return a - b < 0.001f && b - a < 0.001f;
}

static unsigned peak_of(const N64cPanelShadowCell *cells, int count) {
    unsigned peak = 0;
    int i, k;
    for (i = 0; i < count; i++)
        for (k = 0; k < 4; k++)
            if (cells[i].alpha[k] > peak) peak = cells[i].alpha[k];
    return peak;
}

/* The shadow's cells: outside the box, tiling a ring with no overlap, dropped, mirrored, fading with the draw alpha and
 * growing with the draw scale. */
static void verify_panel_shadow_geometry(void) {
    N64cPanelShadowCell cells[N64C_PANEL_SHADOW_CELLS], half[N64C_PANEL_SHADOW_CELLS], twice[N64C_PANEL_SHADOW_CELLS];
    const int n = n64c_panel_shadow_cells(BOX_L, BOX_T, BOX_R, BOX_B, 1, 1, 255, cells, N64C_PANEL_SHADOW_CELLS);
    f32 minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
    unsigned topEdge = 0, bottomEdge = 0, leftEdge = 0, rightEdge = 0, cornerAlpha = 0;
    int i, j, k;

    assert(n > 0 && n <= N64C_PANEL_SHADOW_CELLS);
    for (i = 0; i < n; i++) {
        const N64cPanelShadowCell *c = &cells[i];
        assert(c->w > 0 && c->h > 0);
        /* The box keeps its own look: no cell reaches inside it. */
        assert(!overlaps(c->x, c->y, c->w, c->h, BOX_L, BOX_T, BOX_W, BOX_H));
        for (j = i + 1; j < n; j++) assert(!overlaps(c->x, c->y, c->w, c->h, cells[j].x, cells[j].y, cells[j].w, cells[j].h));
        if (c->x < minX) minX = c->x;
        if (c->y < minY) minY = c->y;
        if (c->x + c->w > maxX) maxX = c->x + c->w;
        if (c->y + c->h > maxY) maxY = c->y + c->h;
        if (c->y + c->h == BOX_T && c->x >= BOX_L && c->x + c->w <= BOX_R && c->alpha[2] > topEdge) topEdge = c->alpha[2];
        if (c->y == BOX_B && c->x >= BOX_L && c->x + c->w <= BOX_R && c->alpha[0] > bottomEdge) bottomEdge = c->alpha[0];
        if (c->x + c->w == BOX_L && c->alpha[1] > leftEdge) leftEdge = c->alpha[1];
        if (c->x + c->w == BOX_L && c->alpha[3] > leftEdge) leftEdge = c->alpha[3];
        if (c->x == BOX_R && c->y >= BOX_T && c->y + c->h <= BOX_B && c->alpha[0] > rightEdge) rightEdge = c->alpha[0];
    }
    /* The bottom right corner's feather has a shadow in it, softer than the peak. */
    cornerAlpha = n64c_panel_shadow_alpha_at(BOX_R + SHADOW_O + 2, BOX_B + SHADOW_D + 2, BOX_L + SHADOW_O,
                                             BOX_T + SHADOW_D, BOX_R + SHADOW_O, BOX_B + SHADOW_D, SHADOW_R, SHADOW_R,
                                             255);
    /* The light is upper left: the shadow falls down and right. It sits one radius past the offset box, so nothing
     * shows above the box's top edge or left of its left edge, and it reaches a radius past the dropped, offset box
     * under the bottom and right. */
    assert(minX >= BOX_L && minY >= BOX_T);
    assert(minX == BOX_L && minY == BOX_T + SHADOW_D - SHADOW_R);
    assert(maxX == BOX_R + SHADOW_O + SHADOW_R && maxY == BOX_B + SHADOW_D + SHADOW_R);
    /* No cell lies above the top edge or left of the left edge, and none touches either edge with any alpha. */
    assert(topEdge == 0 && leftEdge == 0);
    /* Directional presence: full strength under the bottom edge and beside the right edge, and a shadow in the bottom
     * right corner. */
    assert(peak_of(cells, n) == SHADOW_PEAK && bottomEdge == SHADOW_PEAK && rightEdge == SHADOW_PEAK);
    assert(cornerAlpha > 0 && cornerAlpha < SHADOW_PEAK);
    /* The far top right and bottom left corners of the feather fade out to nothing. */
    assert(n64c_panel_shadow_alpha_at(BOX_L, BOX_T + SHADOW_D - SHADOW_R, BOX_L + SHADOW_O, BOX_T + SHADOW_D,
                                      BOX_R + SHADOW_O, BOX_B + SHADOW_D, SHADOW_R, SHADOW_R, 255) == 0);
    assert(n64c_panel_shadow_alpha_at(BOX_L, BOX_B + SHADOW_D + SHADOW_R, BOX_L + SHADOW_O, BOX_T + SHADOW_D,
                                      BOX_R + SHADOW_O, BOX_B + SHADOW_D, SHADOW_R, SHADOW_R, 255) == 0);

    /* The draw alpha scales every corner: half the page alpha is half the shadow, and none is no cell. */
    assert(n64c_panel_shadow_cells(BOX_L, BOX_T, BOX_R, BOX_B, 1, 1, 128, half, N64C_PANEL_SHADOW_CELLS) == n);
    for (i = 0; i < n; i++) {
        assert(half[i].x == cells[i].x && half[i].y == cells[i].y && half[i].w == cells[i].w && half[i].h == cells[i].h);
        for (k = 0; k < 4; k++) {
            const int scaled = (int)(cells[i].alpha[k] * 128 + 127) / 255;
            assert(half[i].alpha[k] <= cells[i].alpha[k] && (int)half[i].alpha[k] - scaled <= 1 &&
                   scaled - (int)half[i].alpha[k] <= 1);
        }
    }
    assert(peak_of(half, n) == (SHADOW_PEAK * 128 + 127) / 255);
    assert(n64c_panel_shadow_cells(BOX_L, BOX_T, BOX_R, BOX_B, 1, 1, 0, half, N64C_PANEL_SHADOW_CELLS) == 0);
    /* A box with no area casts nothing. */
    assert(n64c_panel_shadow_cells(BOX_L, BOX_T, BOX_L, BOX_B, 1, 1, 255, half, N64C_PANEL_SHADOW_CELLS) == 0);

    /* The draw scale (the menu whoosh zoom) scales the radius and the drop. */
    k = n64c_panel_shadow_cells(BOX_L, BOX_T, BOX_R, BOX_B, 2, 2, 255, twice, N64C_PANEL_SHADOW_CELLS);
    assert(k == n);
    minX = minY = 1e9f;
    maxY = -1e9f;
    for (i = 0; i < k; i++) {
        assert(!overlaps(twice[i].x, twice[i].y, twice[i].w, twice[i].h, BOX_L, BOX_T, BOX_W, BOX_H));
        if (twice[i].x < minX) minX = twice[i].x;
        if (twice[i].y < minY) minY = twice[i].y;
        if (twice[i].y + twice[i].h > maxY) maxY = twice[i].y + twice[i].h;
    }
    assert(minX == BOX_L && minY == BOX_T + 2 * (SHADOW_D - SHADOW_R) && maxY == BOX_B + 2 * (SHADOW_D + SHADOW_R));

    /* The box shows its draw rectangle cut to the clip box its group draws inside. The open and close fade draws the
     * Main Menu panel at scaleY 1.2 about its centre while the clip box keeps the unscaled rows (crop_p9_06 of the S21
     * sheet): the box shows the clip box. At scaleY 0.5 the box shows its draw rectangle. */
    {
        f32 l = BOX_L, t = BOX_T - 10, r = BOX_R + 1, b = BOX_B + 11;
        assert(n64c_panel_shadow_shown(&l, &t, &r, &b, BOX_L, BOX_T, BOX_R, BOX_B));
        assert(l == BOX_L && t == BOX_T && r == BOX_R && b == BOX_B);
        l = BOX_L;
        t = BOX_T + 26;
        r = BOX_R;
        b = BOX_B - 26;
        assert(n64c_panel_shadow_shown(&l, &t, &r, &b, BOX_L, BOX_T, BOX_R, BOX_B));
        assert(l == BOX_L && t == BOX_T + 26 && r == BOX_R && b == BOX_B - 26);
        /* A draw rectangle wholly outside the clip box shows nothing. */
        l = BOX_R;
        t = BOX_T;
        r = BOX_R + 20;
        b = BOX_B;
        assert(!n64c_panel_shadow_shown(&l, &t, &r, &b, BOX_L, BOX_T, BOX_R, BOX_B));
    }
}

/* A panel group tagged WIDGET_FLAG_PANEL_SHADOW draws the shadow's cells before it clips to its own box, so the clip
 * never cuts the shadow. Enhanced Menus off, an untagged group or a draw alpha of 0 draw none. */
static void verify_panel_shadow_draw(void) {
    extern void Widget_DrawWidget(void *widget, sm_dldc args);
    union { WidgetLayout lay; unsigned char raw[64]; } panel = {
        .lay = {.alpha = 255, .flags = VISIBLE | 0x200 | WIDGET_FLAG_PANEL_SHADOW, .x = BOX_L, .y = BOX_T,
                .width = BOX_W, .height = BOX_H, .scaleX = 1, .scaleY = 1}};
    N64cPanelShadowCell cells[N64C_PANEL_SHADOW_CELLS];
    sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
    const unsigned short groupType = 1;
    const s32 savedW = g_frontendViewportWidth, savedH = g_frontendViewportHeight;
    int n, i, k, alpha;

    memcpy(panel.raw + 14, &groupType, sizeof groupType);
    g_frontendViewportWidth = 283;
    g_frontendViewportHeight = 221;
    g_displayListCursor = taskCmds;
    clipTracking = 1;
    enhancedMenus = 1;
    for (alpha = 255; alpha >= 64; alpha -= 191) {
        args.alpha = (u8)alpha;
        clipSet = 0;
        gradDrawCount = 0;
        Widget_DrawWidget(&panel, args);
        n = n64c_panel_shadow_cells(BOX_L, BOX_T, BOX_R, BOX_B, 1, 1, alpha, cells, N64C_PANEL_SHADOW_CELLS);
        assert(n > 0 && gradDrawCount == n && clipSet);
        for (i = 0; i < n; i++) {
            assert(gradRectX[i] == cells[i].x && gradRectY[i] == cells[i].y && gradRectW[i] == cells[i].w &&
                   gradRectH[i] == cells[i].h && gradClipWhole[i]);
            for (k = 0; k < 4; k++) assert(gradCorners[i][k] == cells[i].alpha[k] << 24);
        }
    }
    /* The group's own alpha fades the shadow with it. */
    panel.lay.alpha = 128;
    args.alpha = 255;
    gradDrawCount = 0;
    Widget_DrawWidget(&panel, args);
    n = n64c_panel_shadow_cells(BOX_L, BOX_T, BOX_R, BOX_B, 1, 1, 128, cells, N64C_PANEL_SHADOW_CELLS);
    assert(gradDrawCount == n && gradCorners[n - 1][0] == cells[n - 1].alpha[0] << 24);
    panel.lay.alpha = 255;

    /* Mid fade the panel draws at scaleY 1.2 (crop_p9_06) and its group clips its stripes to the unscaled box. The
     * shadow wraps that box with no gap and no cell inside it, so no detached cap band shows above or below it. At
     * scaleY 0.5 the children draw inside the scaled rectangle, and the shadow wraps that. */
    {
        static const f32 scales[] = {1.2f, 0.5f};
        static const int top[] = {BOX_T, BOX_T + 26}, bottom[] = {BOX_B, BOX_B - 25};
        for (k = 0; k < 2; k++) {
            int touchBottom = 0;
            panel.lay.scaleY = scales[k];
            args.alpha = 255;
            gradDrawCount = 0;
            Widget_DrawWidget(&panel, args);
            n = n64c_panel_shadow_cells(BOX_L, (f32)top[k], BOX_R, (f32)bottom[k], 1, scales[k], 255, cells,
                                        N64C_PANEL_SHADOW_CELLS);
            assert(n > 0 && gradDrawCount == n);
            for (i = 0; i < n; i++) {
                /* The -m32 widget path keeps x87 extended precision for the scaled radius, so a cell matches within
                 * a thousandth of a pixel. */
                assert(near_px(gradRectX[i], cells[i].x) && near_px(gradRectY[i], cells[i].y) &&
                       near_px(gradRectW[i], cells[i].w) && near_px(gradRectH[i], cells[i].h));
                assert(!overlaps(gradRectX[i] + 0.001f, gradRectY[i] + 0.001f, gradRectW[i] - 0.002f,
                                 gradRectH[i] - 0.002f, BOX_L, (f32)top[k], BOX_W, (f32)(bottom[k] - top[k])));
                /* Nothing is drawn above the box or left of it, whatever the draw scale. */
                assert(gradRectY[i] + 0.001f >= (f32)top[k] && gradRectX[i] + 0.001f >= BOX_L);
                touchBottom |= near_px(gradRectY[i], (f32)bottom[k]) && gradRectX[i] >= BOX_L &&
                               gradRectX[i] + gradRectW[i] <= BOX_R;
            }
            assert(touchBottom);
        }
        panel.lay.scaleY = 1;
    }

    enhancedMenus = 0;
    gradDrawCount = 0;
    Widget_DrawWidget(&panel, args);
    assert(gradDrawCount == 0);
    enhancedMenus = 1;
    panel.lay.flags &= (u16)~WIDGET_FLAG_PANEL_SHADOW;
    Widget_DrawWidget(&panel, args);
    assert(gradDrawCount == 0);
    panel.lay.flags |= WIDGET_FLAG_PANEL_SHADOW;
    args.alpha = 0;
    Widget_DrawWidget(&panel, args);
    assert(gradDrawCount == 0);

    enhancedMenus = 0;
    clipTracking = 0;
    clipSet = 0;
    g_frontendViewportWidth = savedW;
    g_frontendViewportHeight = savedH;
}

int main(void) {
    font.glyphs['A' - 32].width = 6;
    font.glyphs['A' - 32].height = 8;
    paint(0, 255, 255, 0);
    paint(FOCUSED, 255, 255, 1);
    verify_palette();
    verify_panel_shadow_geometry();
    verify_panel_shadow_draw();
    verify_wrapped_row(DISABLED, 1, 255);
    verify_wrapped_row(DISABLED, 0, 128);
    verify_wrapped_row(0, 1, 128);
    paint_color(DISABLED, 255, 255, 0xE8DABCu, 0);
    paint_color(DISABLED | FOCUSED, 128, 128, 0xE8DABCu, 0);
    pauseRoot = 1;
    paint(0, 255, 255, 0);
    paint(FOCUSED, 255, 255, 1);
    paint_color(DISABLED, 255, 160, 0xE8DABCu, 0);
    paint_color(DISABLED | FOCUSED, 255, 160, 0xE8DABCu, 0);
    paint_color(DISABLED, 128, 80, 0xE8DABCu, 0);
    pauseRoot = 0;
    verify_map_alpha(TRIAL_MAP_INACTIVE, 255, 55);
    verify_map_alpha(TRIAL_MAP_INACTIVE, 128, 27);
    verify_map_alpha(TRIAL_MAP_PENDING, 255, 105);
    verify_map_alpha(TRIAL_MAP_OWNED, 255, 185);
    /* A widget the pause screen tagged WIDGET_FLAG_FULL_TARGET draws across the whole target with the full-wide range;
     * an untagged widget of the same colour and size never does, and nothing does with Enhanced Menus off. */
    {
        WidgetLayout box = {.alpha = 255, .flags = VISIBLE | 1, .x = 91, .y = 73,
                            .width = 101, .height = 76, .scaleX = 1, .scaleY = 1,
                            .colors = {0xC8000000u, 0xC8000000u, 0xC8000000u, 0xC8000000u}};
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        taskFrame.commands = taskCmds;
        g_currentTaskFrame = &taskFrame;
        g_displayListCursor = taskCmds;
        enhancedMenus = 1;
        gradDrawCount = 0; fullWideCount = 0;
        Widget_DrawGradientWidget(&box, args);
        assert(gradDrawCount == 1 && fullWideCount == 0 && gradX == 91 && gradY == 73 && gradW == 101 && gradH == 76);
        box.flags |= WIDGET_FLAG_FULL_TARGET;
        enhancedMenus = 0;
        gradDrawCount = 0; fullWideCount = 0;
        Widget_DrawGradientWidget(&box, args);
        assert(gradDrawCount == 1 && fullWideCount == 0 && gradX == 91 && gradY == 73 && gradW == 101 && gradH == 76);
        enhancedMenus = 1;
        gradDrawCount = 0; fullWideCount = 0;
        Widget_DrawGradientWidget(&box, args);
        assert(gradDrawCount == 2 && fullWideCount == 1);
        assert(gradRectX[0] == 0 && gradRectY[0] == 0 &&
               gradRectW[0] == (f32)(g_frontendViewportWidth + 1) &&
               gradRectH[0] == (f32)(g_frontendViewportHeight + 1));
        assert(gradRectX[1] == 91 && gradRectY[1] == 73 && gradRectW[1] == 101 && gradRectH[1] == 76 &&
               gradColors[1] == (((u32)(127 * 0x72 / 255)) << 24) &&
               gradBottomColors[1] == (((u32)(127 * 0x94 / 255)) << 24));
        {
            WidgetLayout bar = {.alpha = 255, .flags = VISIBLE, .x = 84, .y = 201,
                                .width = 215, .height = 20, .scaleX = 1, .scaleY = 1,
                                .colors = {0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u}};
            g_frontendViewportWidth = 283;
            g_frontendViewportHeight = 221;
            gradDrawCount = 0;
            Widget_DrawGradientWidget(&bar, args);
            assert(gradDrawCount == 1 && gradX == 84 && gradY == 201 && gradW == 215 && gradH == 21);
            /* A page whose rock covers everything has no world behind it: the black bars along the frame's top and
             * bottom edges are not drawn, so no black strip cuts across the zoomed rock. A black pane inside the
             * frame still is. */
            solidBackdrop = 1;
            gradDrawCount = 0;
            Widget_DrawGradientWidget(&bar, args);
            assert(gradDrawCount == 0);
            WidgetLayout top = bar;
            top.y = 0;
            top.height = 18;
            Widget_DrawGradientWidget(&top, args);
            assert(gradDrawCount == 0);
            WidgetLayout pane = bar;
            pane.y = 60;
            pane.height = 100;
            Widget_DrawGradientWidget(&pane, args);
            assert(gradDrawCount == 1 && gradY == 60);
            solidBackdrop = 0;
            enhancedMenus = 0;
            gradDrawCount = 0;
            Widget_DrawGradientWidget(&bar, args);
            assert(gradDrawCount == 1 && gradH == 20);
            g_frontendViewportWidth = 320;
            g_frontendViewportHeight = 240;
        }
        enhancedMenus = 0;
    }
    /* The choice that has the selection publishes its own top left, once. One that does not, or a disabled one,
     * publishes nothing: the position comes from the choice, never from reading its draw commands. */
    {
        extern void Widget_DrawWidget(void *widget, sm_dldc args);
        union { WidgetLayout lay; unsigned char raw[64]; } image = {.lay = layout(255, 0)};
        union { WidgetLayout lay; unsigned char raw[64]; } choice = {.lay = layout(255, 0)};
        void *child = &image;
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        enum { TYPE_AT = 14, NORMAL_AT = 44, SELECTED_AT = 48 };
        const unsigned short image_type = 3, choice_type = 8;
        image.lay.x = 90; image.lay.y = 60;
        memcpy(image.raw + TYPE_AT, &image_type, sizeof image_type);
        choice.lay.x = 5; choice.lay.y = 7;
        memcpy(choice.raw + TYPE_AT, &choice_type, sizeof choice_type);
        memcpy(choice.raw + NORMAL_AT, &child, sizeof child);
        memcpy(choice.raw + SELECTED_AT, &child, sizeof child);
        taskFrame.commands = taskCmds;
        g_currentTaskFrame = &taskFrame;
        g_displayListCursor = taskCmds;
        cursorCalls = 0;
        args.flags = 0;
        Widget_DrawWidget(&choice, args);
        assert(cursorCalls == 0);
        args.flags = FOCUSED | DISABLED;
        Widget_DrawWidget(&choice, args);
        assert(cursorCalls == 0);
        args.flags = FOCUSED;
        Widget_DrawWidget(&choice, args);
        assert(cursorCalls == 1 && cursorX == 5 && cursorY == 7);
        assert(lastItemPak == N64C_PAK_NONE);

        /* Inside a Controller Pak quarter, a Choice widget propagates its quarter part to its cross-screen cursor. */
        {
            struct PakMenuController pakPage;
            WidgetLayout quarter;
            void *quarterPtr = &quarter;
            memset(&pakPage, 0, sizeof pakPage);
            memset(&quarter, 0, sizeof quarter);
            pakPage.players[0].sprite = quarterPtr;
            memcpy(choice.raw, &quarterPtr, sizeof quarterPtr);
            g_pakProfileScreenState = &pakPage;
            lastItemPak = N64C_PAK_NONE;
            Widget_DrawWidget(&choice, args);
            assert(lastItemPak == N64C_PAK_QUARTER_0);
            g_pakProfileScreenState = 0;
            memset(choice.raw, 0, sizeof quarterPtr);
        }
    }
    /* Metallic frame edges are reported only by archive image id (2, 3, 6), never by size or position. */
    {
        extern void Widget_DrawImageWidget(WidgetFrontendDrawImageWidget *, sm_dldc);
        union { WidgetLayout lay; WidgetFrontendDrawImageWidget img; } w = {
            .lay = {.alpha = 255, .flags = VISIBLE, .x = 2, .y = 2,
                    .width = 100, .height = 217, .scaleX = 1, .scaleY = 1}
        };
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        edgeCalls = 0;
        w.img.image = 99;
        Widget_DrawImageWidget(&w.img, args);
        assert(edgeCalls == 0);
        w.img.image = N64C_MENU_FRAME_IMAGE_LEFT;
        Widget_DrawImageWidget(&w.img, args);
        assert(edgeCalls == 1 && edgeSide == 0 && edgeX == 2 && edgeAlpha == 255);
        args.alpha = 128;
        w.lay.x = 182; w.img.image = N64C_MENU_FRAME_IMAGE_RIGHT_WIDE;
        Widget_DrawImageWidget(&w.img, args);
        assert(edgeCalls == 2 && edgeSide == 1 && edgeX == 282 && edgeAlpha == 128);
        args.alpha = 255;
        w.lay.x = 264; w.lay.width = 26; w.lay.height = 209; w.img.image = N64C_MENU_FRAME_IMAGE_RIGHT_NARROW;
        Widget_DrawImageWidget(&w.img, args);
        assert(edgeCalls == 3 && edgeSide == 1 && edgeX == 282);
        assert(imgRectY == 2 && imgRectH == 209);
        /* Enhanced menus expand metallic frame bezel bars across [0..g_frontendViewportHeight] inclusive (all 222 rows
         * when Node_SetDisplayClipBounds(284, 222) set g_frontendViewportHeight = 221), eliminating any bottom gap. */
        enhancedMenus = 1;
        g_frontendViewportWidth = 283;
        g_frontendViewportHeight = 221;
        w.lay.x = 2; w.lay.y = 2; w.lay.width = 100; w.lay.height = 217;
        w.img.image = N64C_MENU_FRAME_IMAGE_LEFT;
        Widget_DrawImageWidget(&w.img, args);
        assert(imgRectY == 0 && imgRectH == 222.0f && artTop == 0 && artBottom == 222);
        w.lay.x = 182; w.img.image = N64C_MENU_FRAME_IMAGE_RIGHT_WIDE;
        Widget_DrawImageWidget(&w.img, args);
        assert(imgRectY == 0 && imgRectH == 222.0f);
        w.lay.x = 264; w.lay.width = 26; w.lay.height = 209; w.img.image = N64C_MENU_FRAME_IMAGE_RIGHT_NARROW;
        Widget_DrawImageWidget(&w.img, args);
        assert(imgRectY == 0 && imgRectH == 222.0f);
        w.lay.x = 10; w.lay.y = 12; w.lay.width = 40; w.lay.height = 30; w.img.image = 99;
        Widget_DrawImageWidget(&w.img, args);
        assert(imgRectY == 12 && imgRectH == 30);
        g_frontendViewportWidth = 320;
        g_frontendViewportHeight = 240;
        enhancedMenus = 0;
    }
    /* The menu code tags the rock and its inset draws by archive image id (1 and 7), with the rows the widget covers.
     * The renderer reads the tags: nothing is worked out from the draw. */
    {
        extern void Widget_DrawImageWidget(WidgetFrontendDrawImageWidget *, sm_dldc);
        union { WidgetLayout lay; WidgetFrontendDrawImageWidget img; } w = {
            .lay = {.alpha = 255, .flags = VISIBLE, .x = 0, .y = 18,
                    .width = 284, .height = 183, .scaleX = 1, .scaleY = 1}
        };
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        static Gfx artCmds[16];
        g_displayListCursor = artCmds;
        artCalls = 0;
        w.img.image = N64C_NATIVE_MENU_ART_ROCK_IMAGE;
        Widget_DrawImageWidget(&w.img, args);
        assert(artCalls == 1 && artImage == N64C_NATIVE_MENU_ART_ROCK_IMAGE && artTop == 18 && artBottom == 201 &&
               artAlpha == 255);
        assert(lastArtFirst < lastItemFirst); /* rock art tag starts before Combine_BindImageTexture TLUT load */
        args.alpha = 128;
        w.lay.x = 18; w.lay.y = 128; w.lay.width = 67; w.lay.height = 73;
        w.img.image = N64C_NATIVE_MENU_ART_INSET_IMAGE;
        Widget_DrawImageWidget(&w.img, args);
        assert(artCalls == 2 && artImage == N64C_NATIVE_MENU_ART_INSET_IMAGE && artTop == 128 && artBottom == 201 &&
               artAlpha == 128);
        /* On a page whose rock covers everything before it (Enhanced Menus, N64C_NEEDS_SOLID_BACKDROP) the inset is the
         * cartridge's rock art that plugs the rock's console hole, drawn at the opacity of that rock: the rock the
         * renderer zooms is whole. It is never a black pane, which showed as black boxes in the lower left quadrant. */
        solidBackdrop = 1;
        args.alpha = 200;
        w.lay.x = 0; w.lay.y = 18; w.lay.width = 284; w.lay.height = 183;
        w.img.image = N64C_NATIVE_MENU_ART_ROCK_IMAGE;
        Widget_DrawImageWidget(&w.img, args);
        assert(artCalls == 3 && artImage == N64C_NATIVE_MENU_ART_ROCK_IMAGE && artAlpha == 200);
        args.alpha = 64;
        w.lay.x = 18; w.lay.y = 128; w.lay.width = 67; w.lay.height = 73;
        w.img.image = N64C_NATIVE_MENU_ART_INSET_IMAGE;
        gradDrawCount = 0;
        imgRectY = imgRectH = 0;
        Widget_DrawImageWidget(&w.img, args);
        assert(artCalls == 4 && artImage == N64C_NATIVE_MENU_ART_INSET_IMAGE && artTop == 128 && artBottom == 201 &&
               artAlpha == 200);
        assert(gradDrawCount == 0 && imgRectY == 128 && imgRectH == 73);
        /* A page with the live world behind it keeps the cartridge's own inset opacity. */
        solidBackdrop = 0;
        Widget_DrawImageWidget(&w.img, args);
        assert(artCalls == 5 && artAlpha == 64);
    }
    paint(DISABLED, 0, 0, 0);
    verify_map_alpha(TRIAL_MAP_INACTIVE, 0, 0);
    return 0;
}
