/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Draws a known multi glyph string through the 64 bit text path (4 byte guest pointers) and checks every glyph the
   flush draws: the order the page sort leaves, the sprite stride, the pen advance and the pages loaded. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/DISPLAY.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/GFX.H"
#include "COMMON/LONE/FRONTEND_VIEWPORT_WIDTH.H"
#include "COMMON/RECTANGLE_DRAW.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/NAME.H"
#include "FRONTEND/PAKMENU.H"
#include "FRONTEND/WIDGET_DRAWTEXTWIDGET.H"
#include "COMMON/TEXTURE.H"
#include "ui/n64c_hud.h"
#include "PORT/NATIVE_OPTIONS.H"
#include "ui/n64c_prompt.h"
#include "ui/n64c_prompt_marks.h"
#include "ui/n64c_pak_part.h"
#include "ui/n64c_steel_caps.h"
#include "ui/n64c_menu_pointer.h"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

enum { VISIBLE = 8, DISABLED = 0x100, SLIDER_TEXT = 0x2000, FRAME_HEAP_BYTES = 0x14000 };
#define MAX_DRAWS 32

typedef struct TestSliderNode {
    N64cGuestPtr parent, next, child;
    s16 id;
    u16 type;
    u8 alpha, pad11;
    u16 flags;
    s16 x, y, width, height;
    s16 offsetX, offsetY;
    f32 scaleX, scaleY;
    s32 reserved;
} TestSliderNode;

typedef struct TestSliderText {
    TestSliderNode node;
    u8 font, style, fontAlt, styleAlt, fontSelected, styleSelected;
    u16 align;
    s32 stringId;
    N64cGuestPtr text;
} TestSliderText;

typedef struct TestSliderImage {
    TestSliderNode node;
    s32 image;
} TestSliderImage;

typedef struct TestSliderGrad {
    TestSliderNode node;
    u32 colors[4];
} TestSliderGrad;

typedef struct TestChoiceNode {
    TestSliderNode node;
    N64cGuestPtr normal;
    N64cGuestPtr selected;
    N64cGuestPtr disabled;
} TestChoiceNode;

/* All guest memory lives in one arena so a 4 byte guest word maps to a host pointer and back. */
static struct {
    char low[0x100];
    GlyphBuffer font;
    char text[64];
    char moreText[2][64]; /* the string table's ids 2 and 3: the prompt's lower lines */
    TextSprite sprites[64];
    TestSliderNode sliderParent;
    TestSliderNode sliderBar;
    TestSliderText sliderLabel;
    Frame frame;
    u8 frameHeap[FRAME_HEAP_BYTES];
    char tail[0x100];
    struct PakMenuController pakPage;
    TestSliderNode quarter[4];
    TestSliderNode quarterGroup, panel;
    TestSliderText prompt, lowerLines[2];
    TestSliderNode window;
    TestSliderText slot[N64C_PAK_PAGE_SLOTS + 1], strip[N64C_PAK_STRIP_COUNT];
    TestSliderText nameHeader, nameLetters, nameNextSlot, nameDone;
    TestSliderImage nameUpDown, nameLeft, nameRight, nameConfirm;
    TestSliderGrad nameDivider, nameDash1, nameDash2, nameDash3;
    TestSliderNode pakRow[2];
    TestChoiceNode pakChoice;
    TestSliderNode foreignScreenRoot, foreignSelGroup;
    TestSliderImage foreignSelImage, foreignNormImage, foreignDisImage;
    TestSliderGrad foreignSelGrad;
    TestSliderText foreignSelText;
} arena;
#define GUEST_BASE 0x1000u
static size_t frameHeapHigh = FRAME_HEAP_BYTES;

static void reset_frame_heap(void) { frameHeapHigh = FRAME_HEAP_BYTES; }

void *n64c_guest_pointer(unsigned int word) {
    if (word == 0) return 0;
    assert(word >= GUEST_BASE && word - GUEST_BASE < sizeof arena);
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    assert((const char *)host >= (const char *)&arena && (const char *)host <= (const char *)&arena + sizeof arena);
    return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
}

BatchRec g_textBatches[16];
N64cGuestPtr g_textGlyphBuffer;
s32 g_textBatchFontId, g_textBatchStyle, g_textBatchCount;
s32 g_textGlyphSpacing, g_textLineHeight, g_textVerticalOffset;
s32 g_textClipTop, g_textClipRight, g_textClipBottom;
s32 g_frontendViewportWidth = 320, g_frontendViewportHeight = 240;
s32 g_widgetTextBatchMode, g_frontendRenderStateInitialized;
struct CacheResourceBlockView g_frontendClipBounds;
N64cGuestPtr g_displayListCursor;
N64cGuestPtr g_currentTaskFrame;
N64cGuestPtr g_pakProfileScreenState;
static int enhancedMenus;
static int fullWideCount;
static int menuFontCount;
static const void *menuFontBegin, *menuFontEnd;
static int edgeCalls, edgeSide, edgeX, edgeAlpha;
static f32 gradX, gradY, gradW, gradH;
static s32 gradDrawCount;

static struct { f32 x, y, w, h; u32 color; unsigned part, pak; const Texture *cap; u32 first, last; } draws[MAX_DRAWS];
static const char *stoppedFor;
static N64cPakPart lastCapPart;
static int drawCount;
static int pageLoads[MAX_DRAWS];
static int pageLoadCount;
static int pauseRoot;
static int lastStyle;
static unsigned pendingPart;
/* Which of the four ports have a device, and what the prompt calls drew. */
static int portHasDevice[4], promptIcons, seatCaps, lastSeatCap, enterCaps;
static N64cInputFamily portFamily[4] = {
    N64C_INPUT_FAMILY_XBOX, N64C_INPUT_FAMILY_XBOX, N64C_INPUT_FAMILY_XBOX, N64C_INPUT_FAMILY_XBOX
};
static int imageDrawCount;
static f32 gradXs[8], gradYs[8], gradWs[8], gradHs[8];
static u32 gradCs[8], gradBottomCs[8];
static f32 imgRectY, imgRectH;
static int recordItemPaks;
static unsigned itemPaks[16];
static int itemPakCount;
static int pointerActive;
static float pointerTestX, pointerTestY, pointerTestPakExtend;
static void *pointerHitElement;

int n64c_menu_pause_root(void) { return pauseRoot; }
int n64c_menu_title_rock_backdrop(void) { return 0; }
int n64c_menu_solid_backdrop(void) { return 0; }
int n64c_menu_in_pause(void) { return 0; }
int n64c_menu_rock_backdrop(void) { return 0; }
int n64c_enhanced_menus(void) { return enhancedMenus; }

extern void Widget_DrawWidget(void *widget, sm_dldc args);
/* Widget_DrawWidget's pointer hover and the draw kinds the test does not reach. */
s32 Menu_PointerDrawPoint(float *x, float *y) {
    if (!pointerActive) return 0;
    *x = pointerTestX;
    *y = pointerTestY;
    return 1;
}
float n64c_menu_pointer_pak_extend_get(void) { return pointerTestPakExtend; }
float n64c_menu_wide_pak_extend_get(void) { return pointerTestPakExtend; }
int n64c_menu_pak_window_get(float *width, float *height) { (void)width; (void)height; return 0; }
int n64c_menu_layout_pak_place(float window_w, float window_h, float ref_w, float ref_h, float rect[4]) {
    (void)window_w; (void)window_h; (void)ref_w; (void)ref_h; (void)rect;
    return 0;
}
int n64c_menu_pointer_hit(float x, float y, N64cMenuRect bounds, N64cMenuRect clip, float *across) {
    if (!pointerActive) {
        (void)x; (void)y; (void)bounds; (void)clip; (void)across;
        assert(0);
        return 0;
    }
    if (!(x >= bounds.x && x < bounds.x + bounds.width && y >= bounds.y && y < bounds.y + bounds.height &&
          x >= clip.x && x < clip.x + clip.width && y >= clip.y && y < clip.y + clip.height))
        return 0;
    *across = (x - bounds.x) / bounds.width;
    return 1;
}
void Menu_PointerDrawHit(void *element, float across, float left, float width) {
    if (!pointerActive) {
        (void)element; (void)across; (void)left; (void)width;
        assert(0);
        return;
    }
    (void)across; (void)left; (void)width;
    pointerHitElement = element;
}
s32 Menu_GetElementHandlerFlags(s32 type) { (void)type; assert(0); return 0; }
s32 Smos_InvokeWidgetCallback(void *widget, sm_dldc args) { (void)widget; (void)args; assert(0); return 0; }
/* The game draws a group's children in order: each node and the nodes after it. */
void Widget_DrawVisibleSiblings(void *widget, sm_dldc args) {
    TestSliderNode *node;
    for (node = widget; node != 0; node = GUEST_GET(node->next, TestSliderNode *)) Widget_DrawWidget(node, args);
}
void N64Eng_ResetRenderState(void) { assert(0); }
void N64Eng_RenderNoop(void) { assert(0); }
extern s32 Widget_ComputeWidgetBounds(struct CacheResourceBlockView *, struct CacheResourceBlockView *,
                                     WidgetLayout *, sm_dldc *);
extern void Widget_DrawGradientWidget(WidgetLayout *widget, sm_dldc args);

static s32 clipCurLeft, clipCurTop, clipCurRight, clipCurBottom;
static s32 clipUsedTop, clipUsedBottom;
static int clipCustom;

void N64Eng_GetClipBounds(s32 *left, s32 *top, s32 *right, s32 *bottom) {
    if (clipCustom) {
        *left = clipCurLeft;
        *top = clipCurTop;
        *right = clipCurRight;
        *bottom = clipCurBottom;
        return;
    }
    *left = *top = 0;
    *right = g_frontendViewportWidth;
    *bottom = g_frontendViewportHeight;
}
void N64Eng_SetClipBounds(u32 left, u32 top, u32 right, u32 bottom) {
    clipCurLeft = (s32)left;
    clipCurTop = (s32)top;
    clipCurRight = (s32)right;
    clipCurBottom = (s32)bottom;
}

static short letterSpacing = 1;
GlyphBuffer *Node_GetGlyphBuffer(s32 id) { assert(id == 0); return &arena.font; }
short Node_GetFontBitmapCount(s32 id) { (void)id; return 4; }
short Node_GetFontLetterSpacing(s32 id) { (void)id; return letterSpacing; }
short Node_GetFontMetricAtA(s32 id) { (void)id; return 0; }
short Node_GetFontMetricAtC(s32 id) { (void)id; return 8; }
char *Node_GetStringByIndex(s32 id) {
    assert(id >= 1 && id <= 3);
    return id == 1 ? arena.text : arena.moreText[id - 2];
}
s32 XPlus_StringLength(u8 *text) { return (s32)strlen((char *)text); }

s32 Node_MeasureTextPrefix(s32 font, u8 *text, s32 length) {
    s32 i, total = 0;
    (void)font;
    for (i = 0; i < length; i++) total += arena.font.glyphs[text[i] - 32].width;
    return total + Node_GetFontLetterSpacing(0) * (length - 1);
}

void *ESmem_AllocateFrameHeapHigh(s32 size) {
    /* Match E_SMEM.c: 8-byte aligned bump-down from the top of the frame heap, asserting it never underflows. */
    size_t amount = (size_t)((size + 7) & ~7);
    assert(amount <= frameHeapHigh);
    frameHeapHigh -= amount;
    return arena.frameHeap + frameHeapHigh;
}

void XPlus_SortArray(char *array, s32 count, s32 size, s32 (*compare)(char *, char *)) {
    /* The game sorts the queued sprites by page (glyph) with its own comparator. */
    (void)compare;
    qsort(array, (size_t)count, (size_t)size, (int (*)(const void *, const void *))compare);
}
s32 Node_CompareRecordShortValuesRomEntry(char *a, char *b) {
    return (s32)((TextSprite *)a)->glyph - (s32)((TextSprite *)b)->glyph;
}

s32 Node_ClampRectToClip(struct CacheResourceBlockView *rect, struct CacheResourceBlockView *clip) {
    (void)rect; (void)clip;
    return 1;
}
void Combine_ConfigurePrimitiveRenderFlags(s32 flags) { assert(flags == 0x53333 || flags == 0x53533); }
static const Texture *boundCap; /* the cap image bound for the quad that follows, 0 for the font pages */
void Combine_BindImageTexture(void *texture) {
    boundCap = texture == &arena.font ? 0 : texture;
}
s32 Node_GetImageTexture(s32 id, s32 mode) { (void)id; (void)mode; imageDrawCount++; return n64c_guest_word(&arena.font); }
void *Node_GetBankTileTexture(u8 page, s32 fontId, s32 style) {
    assert(fontId == 0 && style == 0);
    lastStyle = style;
    pageLoads[pageLoadCount++] = page;
    return &arena.font;
}

void Rect_DrawRect(f32 x, f32 y, f32 depth, f32 width, f32 height, u32 color) {
    if (depth == 0.0f && !boundCap) {
        imgRectY = y;
        imgRectH = height;
        clipUsedTop = clipCurTop;
        clipUsedBottom = clipCurBottom;
        return;
    }
    assert(drawCount < MAX_DRAWS && (depth == 10 || (depth == 0 && boundCap)));
    draws[drawCount].cap = boundCap;
    draws[drawCount].x = x; draws[drawCount].y = y; draws[drawCount].w = width; draws[drawCount].h = height;
    draws[drawCount].color = color;
    draws[drawCount].first = g_displayListCursor.gword;
    g_displayListCursor.gword += 8 * 6; /* a textured rectangle and its state are several commands */
    draws[drawCount].last = g_displayListCursor.gword;
    drawCount++;
}
void Rect_DrawGradientRectangle(f32 x, f32 y, s32 z, f32 width, f32 height, s32 c0, s32 c1, s32 c2, s32 c3) {
    (void)z; (void)c1; (void)c2; (void)c3;
    if (gradDrawCount < 8) {
        gradXs[gradDrawCount] = x;
        gradYs[gradDrawCount] = y;
        gradWs[gradDrawCount] = width;
        gradHs[gradDrawCount] = height;
        gradCs[gradDrawCount] = (u32)c0;
        gradBottomCs[gradDrawCount] = (u32)c2;
    }
    gradX = x; gradY = y; gradW = width; gradH = height;
    clipUsedTop = clipCurTop;
    clipUsedBottom = clipCurBottom;
    gradDrawCount++;
}
void n64c_native_menu_item(const void *first, const void *last, const void *widget, unsigned part, unsigned pak) {
    (void)widget;
    if (recordItemPaks && itemPakCount < 16) itemPaks[itemPakCount++] = pak;
    if (drawCount == 0) return;
    if (part == 0 || (part == 1 && (first == last || !draws[drawCount - 1].cap))) return;
    assert(first == n64c_guest_pointer(draws[drawCount - 1].first) && last == n64c_guest_pointer(draws[drawCount - 1].last));
    draws[drawCount - 1].part = part;
    draws[drawCount - 1].pak = pak;
    if (part == 1 && draws[drawCount - 1].cap) lastCapPart = (N64cPakPart)pak;
}
long long n64c_boot_missing(const char *symbol) {
    stoppedFor = symbol;
    return 0;
}
void n64c_native_menu_cursor(int x, int y) { (void)x; (void)y; }
static int artCalls, artImage, artTop, artBottom, artAlpha;
static int underlayEverOn, underlayNow, underlayX, underlayY;
static unsigned fadeNow, fadeLast, roleNow, roleLast;
void Combine_SetNativeImageEdgeFade(unsigned edges) {
    fadeNow = edges;
    if (edges) fadeLast = edges;
}
void Combine_SetNativeImageRole(unsigned role) {
    roleNow = role;
    if (role) roleLast = role;
}
void Combine_RegisterMedallionBarTexture(void *texPtr) { (void)texPtr; }
int n64c_menu_container_kind(void) { return 0; }
void Combine_SetNativeImageUnderlay(void *under, int texelX, int texelY) {
    underlayNow = under != 0;
    underlayEverOn |= underlayNow;
    underlayX = texelX;
    underlayY = texelY;
}
void n64c_native_menu_art(const void *first, const void *last, int image, int top, int bottom, int left, int right,
                       int alpha) {
    (void)first; (void)last; (void)left; (void)right;
    artCalls++;
    artImage = image;
    artTop = top;
    artBottom = bottom;
    artAlpha = alpha;
}
void n64c_native_full_wide_range(const void *root, const void *begin, const void *end) {
    (void)root; (void)begin; (void)end;
    fullWideCount++;
}
void n64c_native_menu_font_range(const void *root, const void *begin, const void *end) {
    (void)root;
    menuFontCount++;
    menuFontBegin = begin;
    menuFontEnd = end;
}
void n64c_native_menu_frame_edge(int right_side, int native_x, int alpha) {
    edgeCalls++;
    edgeSide = right_side;
    edgeX = native_x;
    edgeAlpha = alpha;
}
N64cInputFamily n64c_input_menu_family(void) { return N64C_INPUT_FAMILY_KBM; }
N64cInputFamily n64c_input_player_family(int port) {
    return (port >= 0 && port < 4) ? portFamily[port] : N64C_INPUT_FAMILY_KBM;
}
void n64c_steel_cap_for_prompt(N64cInputFamily family, N64cPromptGlyph glyph, N64cSteelCap *out) {
    memset(out, 0, sizeof *out);
    if (family == N64C_INPUT_FAMILY_KBM && glyph == N64C_PROMPT_CONFIRM) {
        strcpy(out->icon, "kb_enter");
    } else {
        out->icon[0] = (char)('a' + glyph);
    }
}
/* The mark the stub gives one string id, as the menu's table gives it by cart, language and id: none while markId is -1.
 * namedInputs gives the first line of the game's prompt the span of its A, and the second line ("BUTTON TO") the prompt
 * word mark of its BUTTON, for the Controller Pak cases. */
static int markId = -1, markGlyph, markFrom, markTo, markWordFrom, markWordTo;
static const char *markKeyWord;
static int namedInputs;
int n64c_frontend_mark(int string_id, N64cPromptMark *out) {
    memset(out, 0, sizeof *out);
    if (namedInputs && string_id == 1) {
        out->glyph = N64C_PROMPT_CONFIRM; out->from = 10; out->to = 11;
        return 1;
    }
    if (namedInputs && string_id == 2) {
        out->glyph = N64C_MARK_PROMPT_WORD; out->word_to = 6; out->key_word = "KEY";
        return 1;
    }
    if (string_id != markId) return 0;
    out->glyph = markGlyph; out->from = markFrom; out->to = markTo;
    out->word_from = markWordFrom; out->word_to = markWordTo; out->key_word = markKeyWord;
    return 1;
}
/* The noun of the input the menu's device shows: a key while the keyboard drives the menu, else a button. */
static N64cPromptNoun menuNoun = N64C_PROMPT_NOUN_KEY;
static N64cPromptNoun portNoun[4] = {N64C_PROMPT_NOUN_BUTTON, N64C_PROMPT_NOUN_BUTTON,
                                     N64C_PROMPT_NOUN_BUTTON, N64C_PROMPT_NOUN_BUTTON};
int n64c_input_player_prompt_cap(int port, int glyph, N64cSteelCap *out, N64cPromptNoun *noun) {
    (void)glyph;
    if (port < 0 || port >= 4 || !portHasDevice[port]) return 0;
    memset(out, 0, sizeof *out);
    out->icon[0] = (char)('0' + port);
    if (noun) *noun = portNoun[port];
    return 1;
}
static N64cSteelCap boundCell;
static int cellBound, cellFocused;
static int cellFocusExtend;
int n64c_native_ui_bind_focus_get(const void *widget, int *extend) {
    (void)widget;
    *extend = cellFocusExtend;
    return cellFocused;
}
int n64c_native_ui_bind_bracket_alpha(double seconds) { (void)seconds; return 220; }
f64 N64Eng_GetTimeSeconds(void) { return 0.0; }
int n64c_native_ui_bind_cap_get(const void *widget, N64cSteelCap *cap) {
    (void)widget;
    if (!cellBound) return 0;
    *cap = boundCell;
    return 1;
}
static const char *menuCapIcon;
int n64c_input_menu_prompt_cap(int glyph, N64cSteelCap *out, N64cPromptNoun *noun) {
    memset(out, 0, sizeof *out);
    if (menuCapIcon) strcpy(out->icon, menuCapIcon);
    else out->icon[0] = (char)('a' + glyph);
    if (noun) *noun = menuNoun;
    return 1;
}
void n64c_steel_cap_size(const N64cSteelCap *cap, int *w, int *h) {
    if (strcmp(cap->icon, "kb_enter") == 0) *w = 28;
    else if (strcmp(cap->icon, "n64_a") == 0) *w = 13;
    else if (cap->icon[0] >= '0' && cap->icon[0] <= '3') *w = 13;
    else *w = cap->icon[0] == 'b' ? 12 : 20; /* prompt glyph 1 is the 12 wide cap */
    *h = 13;
}
int n64c_steel_cap_rgba16(const N64cSteelCap *cap, uint8_t *dst, int max_texels, int *w, int *h, int *stride) {
    int cw, ch;
    if (strcmp(cap->icon, "kb_enter") == 0) {
        enterCaps++;
    } else if (cap->icon[0] >= '0' && cap->icon[0] <= '3') {
        seatCaps++;
        lastSeatCap = cap->icon[0] - '0';
    } else if (cap->icon[0] >= 'a' && cap->icon[0] <= 'z') {
        promptIcons++;
    }
    n64c_steel_cap_size(cap, &cw, &ch);
    assert(max_texels == 2048);
    memset(dst, 0x5A, 8);
    *w = cw * 2; *h = ch * 2; *stride = cw * 2;
    return *stride * *h;
}
s32 Frontend_GetImagePixelType(u8 *record) { return *record == 1 || *record == 5 ? 16 : 4; }
s32 Frontend_HasImageFormatMaskComponent(u8 *record) { return *record == 5; }

static int centerText; /* draw_string centres its text in the widget box */

static void draw_string_scale(const char *s, u16 flags, f32 scale) {
    union { WidgetLayout layout; TextWidget text; } widget;
    sm_dldc args = {.alpha = 255, .flags = flags, .XScale = scale, .YScale = scale};
    memset(&widget, 0, sizeof widget);
    widget.layout = (WidgetLayout){.alpha = 255, .flags = VISIBLE, .x = 10, .y = 20,
                                   .width = 200, .height = 10, .scaleX = 1, .scaleY = 1};
    widget.text.align = centerText ? 1 : 0;
    widget.text.style = 0;
    widget.text.styleAlt = 1;
    widget.text.styleSelected = 2;
    widget.text.stringId = 1;
    strcpy(arena.text, s);
    drawCount = pageLoadCount = 0;
    Widget_DrawTextWidget(&widget.text, args);
    Widget_FlushTextBatches();
}

static void draw_string_flags(const char *s, u16 flags) {
    reset_frame_heap();
    draw_string_scale(s, flags, 1.0f);
}

static void draw_string(const char *s) { draw_string_flags(s, 0); }

static void draw_slider_pct(const char *s, s16 bar_width) {
    sm_dldc args = {.alpha = 255, .flags = 0, .XScale = 1, .YScale = 1};
    memset(&arena.sliderParent, 0, sizeof arena.sliderParent);
    memset(&arena.sliderBar, 0, sizeof arena.sliderBar);
    memset(&arena.sliderLabel, 0, sizeof arena.sliderLabel);
    arena.sliderParent.type = 9;
    arena.sliderParent.flags = VISIBLE;
    arena.sliderParent.width = 195;
    arena.sliderParent.height = 12;
    arena.sliderParent.scaleX = arena.sliderParent.scaleY = 1.0f;
    GUEST_SET(arena.sliderParent.child, &arena.sliderBar);

    arena.sliderBar.type = 6;
    arena.sliderBar.flags = VISIBLE;
    arena.sliderBar.x = 119;
    arena.sliderBar.y = 2;
    arena.sliderBar.width = bar_width;
    arena.sliderBar.height = 8;
    arena.sliderBar.scaleX = arena.sliderBar.scaleY = 1.0f;
    GUEST_SET(arena.sliderBar.parent, &arena.sliderParent);
    GUEST_SET(arena.sliderBar.next, &arena.sliderLabel.node);

    arena.sliderLabel.node.type = 4;
    arena.sliderLabel.node.alpha = 255;
    arena.sliderLabel.node.flags = VISIBLE | SLIDER_TEXT;
    arena.sliderLabel.node.x = 117;
    arena.sliderLabel.node.y = 0;
    arena.sliderLabel.node.width = 68;
    arena.sliderLabel.node.height = 12;
    arena.sliderLabel.node.scaleX = arena.sliderLabel.node.scaleY = 1.0f;
    GUEST_SET(arena.sliderLabel.node.parent, &arena.sliderParent);
    arena.sliderLabel.align = 1 | 4;
    arena.sliderLabel.stringId = 1;
    strcpy(arena.text, s);
    drawCount = pageLoadCount = 0;
    Widget_DrawTextWidget((TextWidget *)(void *)&arena.sliderLabel, args);
    Widget_FlushTextBatches();
}

/* The prompt of one Controller Pak quarter: the seat's idle panel, a group of three text lines (the first names the A
   button) two levels under that quarter's root widget. */
static void draw_pak_prompt_ordered(int seat, int inPage, int reverse) {
    sm_dldc args = {.alpha = 255, .flags = 0, .XScale = 1, .YScale = 1};
    TestSliderText *line[3];
    int i;
    line[0] = &arena.prompt;
    line[1] = &arena.lowerLines[0];
    line[2] = &arena.lowerLines[1];
    memset(&arena.pakPage, 0, sizeof arena.pakPage);
    memset(arena.quarter, 0, sizeof arena.quarter);
    memset(&arena.quarterGroup, 0, sizeof arena.quarterGroup);
    memset(&arena.panel, 0, sizeof arena.panel);
    memset(&arena.prompt, 0, sizeof arena.prompt);
    memset(arena.lowerLines, 0, sizeof arena.lowerLines);
    for (i = 0; i < 4; i++) GUEST_SET(arena.pakPage.players[i].sprite, &arena.quarter[i]);
    /* The panel is the seat's current panel and idle, as the game's refresh leaves it for a player who has not joined. */
    GUEST_SET(arena.pakPage.players[seat].menuWidget, &arena.panel);
    arena.pakPage.players[seat].state = 0;
    GUEST_SET(arena.quarterGroup.parent, &arena.quarter[seat]);
    arena.panel.type = 1;
    arena.panel.alpha = 255;
    arena.panel.flags = VISIBLE;
    arena.panel.width = 100;
    arena.panel.height = 40;
    arena.panel.scaleX = arena.panel.scaleY = 1.0f;
    GUEST_SET(arena.panel.parent, &arena.quarterGroup);
    for (i = 0; i < 3; i++) {
        line[i]->node.type = 4;
        line[i]->node.alpha = 255;
        line[i]->node.flags = VISIBLE;
        line[i]->node.width = 100;
        line[i]->node.height = 10;
        line[i]->node.scaleX = line[i]->node.scaleY = 1.0f;
        line[i]->stringId = i + 1;
        GUEST_SET(line[i]->node.parent, &arena.panel);
    }
    if (reverse) {
        GUEST_SET(arena.panel.child, line[2]);
        GUEST_SET(line[2]->node.next, line[1]);
        GUEST_SET(line[1]->node.next, line[0]);
    } else {
        GUEST_SET(arena.panel.child, line[0]);
        GUEST_SET(line[0]->node.next, line[1]);
        GUEST_SET(line[1]->node.next, line[2]);
    }
    if (inPage) GUEST_SET(g_pakProfileScreenState, &arena.pakPage);
    else GUEST_SET(g_pakProfileScreenState, 0);
    strcpy(arena.text, "PRESS THE A");
    strcpy(arena.moreText[0], "BUTTON TO");
    strcpy(arena.moreText[1], "LOAD");
    reset_frame_heap();
    drawCount = pageLoadCount = promptIcons = seatCaps = 0;
    namedInputs = 1;
    Widget_DrawWidget(&arena.panel, args);
    Widget_FlushTextBatches();
    namedInputs = 0;
    GUEST_SET(g_pakProfileScreenState, 0);
}

static void draw_pak_prompt(int seat, int inPage) { draw_pak_prompt_ordered(seat, inPage, 0); }

/* The load prompt of the Controller Pak page belongs to the quarter's player: it shows only for a player with a device,
   as that device's cap, and a prompt outside the page keeps the menu's own cap. */
static void test_pak_prompt_per_player(void) {
    int seat, other;
    for (seat = 0; seat < 4; seat++) {
        for (other = 0; other < 4; other++) portHasDevice[other] = other != seat;
        draw_pak_prompt(seat, 1);
        assert(drawCount == 0 && seatCaps == 0 && promptIcons == 0); /* nothing plugged in: no prompt at all */
        for (other = 0; other < 4; other++) portHasDevice[other] = other == seat;
        draw_pak_prompt(seat, 1);
        assert(drawCount > 0 && seatCaps == 1 && lastSeatCap == seat && promptIcons == 0);
        assert(lastCapPart == n64c_pak_seat_part(seat)); /* the cap moves with its quarter's part */
    }
    for (other = 0; other < 4; other++) portHasDevice[other] = 0;
    draw_pak_prompt(1, 0);
    assert(drawCount > 0 && seatCaps == 0 && promptIcons == 1);

    /* Split 3-line Controller Pak Load prompt ("PRESS THE A" / "BUTTON TO" / "LOAD") in either sibling order:
     * a gamepad seat (BUTTON noun) keeps "BUTTON TO", while a KBM seat (KEY noun) rewrites it to "KEY TO". */
    {
        int rev, k, keys, bees;
        portHasDevice[0] = 1;
        portHasDevice[1] = 1;
        portNoun[0] = N64C_PROMPT_NOUN_BUTTON;
        portNoun[1] = N64C_PROMPT_NOUN_KEY;
        for (rev = 0; rev < 2; rev++) {
            draw_pak_prompt_ordered(0, 1, rev);
            for (k = keys = bees = 0; k < drawCount; k++) {
                keys += draws[k].part == 2u + (unsigned)('K' - 32);
                bees += draws[k].part == 2u + (unsigned)('B' - 32);
            }
            assert(seatCaps == 1 && lastSeatCap == 0 && keys == 0 && bees == 1);
            draw_pak_prompt_ordered(1, 1, rev);
            for (k = keys = bees = 0; k < drawCount; k++) {
                keys += draws[k].part == 2u + (unsigned)('K' - 32);
                bees += draws[k].part == 2u + (unsigned)('B' - 32);
            }
            assert(seatCaps == 1 && lastSeatCap == 1 && keys == 1 && bees == 0);
        }
        portNoun[0] = portNoun[1] = N64C_PROMPT_NOUN_BUTTON;
        portHasDevice[0] = portHasDevice[1] = 0;
    }

    /* While the keyboard drives the menu (player 1's device is the keyboard) every quarter's load prompt names player 1's
       confirm key, as the tabs name theirs, and with a pad on player 1 a quarter keeps its own cap. */
    portHasDevice[0] = portHasDevice[1] = 1;
    portFamily[0] = N64C_INPUT_FAMILY_KBM;
    draw_pak_prompt(1, 1);
    assert(seatCaps == 1 && lastSeatCap == 0);
    draw_pak_prompt(0, 1);
    assert(seatCaps == 1 && lastSeatCap == 0);
    portFamily[0] = N64C_INPUT_FAMILY_XBOX;
    draw_pak_prompt(1, 1);
    assert(seatCaps == 1 && lastSeatCap == 1);
    portHasDevice[0] = portHasDevice[1] = 0;
}

/* A page whose root has the given number of children (the last is spare), each a text widget, and a strip group under
   slot 7: the widget draws one glyph, tagged by where it sits. */
static void build_pak_page(int slots) {
    int i;
    memset(&arena.window, 0, sizeof arena.window);
    memset(arena.slot, 0, sizeof arena.slot);
    memset(arena.strip, 0, sizeof arena.strip);
    memset(&arena.pakPage, 0, sizeof arena.pakPage);
    GUEST_SET(arena.pakPage.window, &arena.window);
    GUEST_SET(arena.window.child, &arena.slot[0]);
    for (i = 0; i < slots; i++) {
        arena.slot[i].node.type = 4;
        arena.slot[i].node.alpha = 255;
        arena.slot[i].node.flags = VISIBLE;
        arena.slot[i].node.width = 100;
        arena.slot[i].node.height = 10;
        arena.slot[i].node.scaleX = arena.slot[i].node.scaleY = 1.0f;
        arena.slot[i].stringId = 1;
        GUEST_SET(arena.slot[i].node.parent, &arena.window);
        if (i + 1 < slots) GUEST_SET(arena.slot[i].node.next, &arena.slot[i + 1]);
    }
    GUEST_SET(arena.slot[N64C_PAK_STRIP_SLOT].node.child, &arena.strip[0]);
    for (i = 0; i < N64C_PAK_STRIP_COUNT; i++) {
        arena.strip[i].node = arena.slot[0].node;
        arena.strip[i].stringId = 1;
        GUEST_SET(arena.strip[i].node.parent, &arena.slot[N64C_PAK_STRIP_SLOT]);
        GUEST_SET(arena.strip[i].node.next, i + 1 < N64C_PAK_STRIP_COUNT ? (void *)&arena.strip[i + 1] : 0);
    }
    GUEST_SET(g_pakProfileScreenState, &arena.pakPage);
}

static unsigned draw_pak_widget(TestSliderText *widget) {
    sm_dldc args = {.alpha = 255, .flags = 0, .XScale = 1, .YScale = 1};
    strcpy(arena.text, "H");
    reset_frame_heap();
    drawCount = pageLoadCount = 0;
    Widget_DrawTextWidget((TextWidget *)(void *)widget, args);
    Widget_FlushTextBatches();
    assert(drawCount == 1);
    return draws[0].pak;
}

/* Each widget of the Controller Pak page draws with the part its slot names (n64c_pak_part.h), and a page of another
   shape stops by name instead of guessing. */
static void test_pak_page_parts(void) {
    int i;
    build_pak_page(N64C_PAK_PAGE_SLOTS);
    for (i = 0; i < N64C_PAK_PAGE_SLOTS; i++) {
        if (i == N64C_PAK_STRIP_SLOT) continue;
        assert(draw_pak_widget(&arena.slot[i]) == (unsigned)n64c_pak_page_part((unsigned)i, 0));
    }
    assert(draw_pak_widget(&arena.slot[12]) == N64C_PAK_BAR_LEFT && draw_pak_widget(&arena.slot[13]) == N64C_PAK_BAR_RIGHT);
    assert(draw_pak_widget(&arena.slot[4]) == N64C_PAK_ROCK && draw_pak_widget(&arena.slot[5]) == N64C_PAK_PANEL);
    for (i = 0; i < N64C_PAK_STRIP_COUNT; i++)
        assert(draw_pak_widget(&arena.strip[i]) == (unsigned)n64c_pak_strip_part((unsigned)i));
    assert(draw_pak_widget(&arena.strip[2]) == N64C_PAK_SCAN_TOP && draw_pak_widget(&arena.strip[24]) == N64C_PAK_SCAN_BOTTOM);
    assert(draw_pak_widget(&arena.strip[39]) == N64C_PAK_SCAN_LEFT && draw_pak_widget(&arena.strip[7]) == N64C_PAK_SCAN_RIGHT);
    assert(stoppedFor == 0);
    GUEST_SET(arena.pakPage.window, 0);
    assert(draw_pak_widget(&arena.slot[4]) == N64C_PAK_NONE); /* a widget outside the page is no part */
    build_pak_page(N64C_PAK_PAGE_SLOTS + 1);
    draw_pak_widget(&arena.slot[4]);
    assert(stoppedFor != 0 && strcmp(stoppedFor, "Controller Pak page layout") == 0);
    stoppedFor = 0;
    build_pak_page(N64C_PAK_PAGE_SLOTS);
    GUEST_SET(arena.strip[N64C_PAK_STRIP_COUNT - 2].node.next, 0); /* one strip short */
    draw_pak_widget(&arena.strip[0]);
    assert(stoppedFor != 0 && strcmp(stoppedFor, "Controller Pak strip group layout") == 0);
    stoppedFor = 0;
    GUEST_SET(g_pakProfileScreenState, 0);
}

/* State 12 Controller Pak profile name entry legend: a keyboard seat hides LETTERS / NEXT SLOT (y=40..58) and shows
   only the kb_enter cap (28x13) + dash + DONE shifted up below the divider with clean spacing; a controller seat keeps
   all 3 rows and swaps image 183 for that seat's confirm steel cap. */
static void init_name_node(TestSliderNode *n, u16 type, s16 x, s16 y, s16 w, s16 h, void *parent, void *next) {
    memset(n, 0, sizeof *n);
    n->type = type;
    n->alpha = 255;
    n->flags = VISIBLE;
    n->x = x; n->y = y; n->width = w; n->height = h;
    n->scaleX = n->scaleY = 1.0f;
    GUEST_SET(n->parent, parent);
    GUEST_SET(n->next, next);
}

static void draw_pak_name_entry_panel(int seat, N64cInputFamily family) {
    sm_dldc args = {.alpha = 255, .flags = 0, .XScale = 1, .YScale = 1};
    int i;
    memset(&arena.pakPage, 0, sizeof arena.pakPage);
    memset(arena.quarter, 0, sizeof arena.quarter);
    memset(&arena.quarterGroup, 0, sizeof arena.quarterGroup);
    memset(&arena.panel, 0, sizeof arena.panel);
    for (i = 0; i < 4; i++) GUEST_SET(arena.pakPage.players[i].sprite, &arena.quarter[i]);
    GUEST_SET(arena.pakPage.players[seat].menuWidget, &arena.panel);
    arena.pakPage.players[seat].state = 12;
    GUEST_SET(arena.quarterGroup.parent, &arena.quarter[seat]);
    init_name_node(&arena.panel, 1, 23, 0, 67, 77, &arena.quarterGroup, 0);
    GUEST_SET(arena.panel.child, &arena.nameHeader.node);

    init_name_node(&arena.nameHeader.node, 4, 9, 0, 54, 10, &arena.panel, &arena.nameDivider.node);
    arena.nameHeader.stringId = 1;
    init_name_node(&arena.nameDivider.node, 6, 0, 34, 66, 2, &arena.panel, &arena.nameUpDown.node);
    arena.nameDivider.colors[0] = 0xFFFFFFFFu;
    init_name_node(&arena.nameUpDown.node, 3, 3, 40, 10, 10, &arena.panel, &arena.nameDash1.node);
    arena.nameUpDown.image = 184;
    init_name_node(&arena.nameDash1.node, 6, 16, 44, 2, 1, &arena.panel, &arena.nameLetters.node);
    arena.nameDash1.colors[0] = 0xFFFFFFFFu;
    init_name_node(&arena.nameLetters.node, 4, 21, 41, 44, 9, &arena.panel, &arena.nameLeft.node);
    arena.nameLetters.stringId = 2;
    init_name_node(&arena.nameLeft.node, 3, 3, 53, 4, 10, &arena.panel, &arena.nameRight.node);
    arena.nameLeft.image = 195;
    init_name_node(&arena.nameRight.node, 3, 9, 53, 4, 10, &arena.panel, &arena.nameDash2.node);
    arena.nameRight.image = 196;
    init_name_node(&arena.nameDash2.node, 6, 16, 58, 2, 1, &arena.panel, &arena.nameNextSlot.node);
    arena.nameDash2.colors[0] = 0xFFFFFFFFu;
    init_name_node(&arena.nameNextSlot.node, 4, 21, 54, 44, 9, &arena.panel, &arena.nameConfirm.node);
    arena.nameNextSlot.stringId = 2;
    init_name_node(&arena.nameConfirm.node, 3, 2, 64, 13, 13, &arena.panel, &arena.nameDash3.node);
    arena.nameConfirm.image = N64C_MENU_IMAGE_PAK_NAME_A;
    init_name_node(&arena.nameDash3.node, 6, 16, 71, 2, 1, &arena.panel, &arena.nameDone.node);
    arena.nameDash3.colors[0] = 0xFFFFFFFFu;
    init_name_node(&arena.nameDone.node, 4, 21, 67, 30, 10, &arena.panel, 0);
    arena.nameDone.stringId = 3;

    strcpy(arena.text, "H");         /* header (1 glyph) */
    strcpy(arena.moreText[0], "L");  /* LETTERS / NEXT SLOT (1 glyph each) */
    strcpy(arena.moreText[1], "D");  /* DONE (1 glyph) */
    portFamily[seat] = family;
    portHasDevice[seat] = 1;
    GUEST_SET(g_pakProfileScreenState, &arena.pakPage);
    reset_frame_heap();
    drawCount = pageLoadCount = promptIcons = seatCaps = enterCaps = imageDrawCount = gradDrawCount = 0;
    Widget_DrawWidget(&arena.panel, args);
    Widget_FlushTextBatches();
    GUEST_SET(g_pakProfileScreenState, 0);
}

static void test_pak_name_entry_indicators(void) {
    int i, caps, ds, hs, ls;

    /* Keyboard player: LETTERS and NEXT SLOT hidden; only header + divider + kb_enter (28x13) + shifted dash + DONE. */
    draw_pak_name_entry_panel(0, N64C_INPUT_FAMILY_KBM);
    assert(imageDrawCount == 0);          /* images 184, 195, 196 hidden; image 183 replaced by kb_enter */
    assert(enterCaps == 1 && seatCaps == 0 && promptIcons == 0);
    assert(gradDrawCount == 2);           /* divider (y=34) + DONE dash (y=49), no LETTERS/NEXT SLOT dashes */
    assert(gradXs[0] == 23.0f && gradYs[0] == 34.0f);
    assert(gradXs[1] == 23.0f + 16.0f + 15.0f && gradYs[1] == 71.0f - 22.0f);
    assert(drawCount == 3);               /* kb_enter cap + 'H' (header) + 'D' (DONE); no 'L' glyphs */
    caps = ds = hs = ls = 0;
    for (i = 0; i < drawCount; i++) {
        if (draws[i].cap != 0) {
            caps++;
            assert(draws[i].x == 23.0f + 2.0f && draws[i].y == 64.0f - 22.0f &&
                   draws[i].w == 28.0f && draws[i].h == 13.0f);
            assert(draws[i].x + draws[i].w < gradXs[1]); /* kb_enter never overlaps DONE dash */
        } else if (draws[i].part == 2u + (unsigned)('D' - 32)) {
            ds++;
            assert(draws[i].x == 23.0f + 21.0f + 15.0f && draws[i].y == 67.0f - 22.0f);
        } else if (draws[i].part == 2u + (unsigned)('H' - 32)) {
            hs++;
            assert(draws[i].x == 23.0f + 9.0f && draws[i].y == 0.0f);
        } else if (draws[i].part == 2u + (unsigned)('L' - 32)) {
            ls++;
        }
    }
    assert(caps == 1 && ds == 1 && hs == 1 && ls == 0);

    /* Controller player: all 3 rows kept at original positions, image 183 swapped for player's confirm steel cap. */
    draw_pak_name_entry_panel(1, N64C_INPUT_FAMILY_PS4);
    assert(imageDrawCount == 3);          /* images 184, 195, 196 stay; image 183 swapped for player confirm cap */
    assert(enterCaps == 0 && seatCaps == 1 && lastSeatCap == 1 && promptIcons == 0);
    assert(gradDrawCount == 4);           /* divider + all 3 row dashes */
    assert(gradXs[3] == 23.0f + 16.0f && gradYs[3] == 71.0f);
    assert(drawCount == 5);               /* confirm cap + 'D' + 'H' + two 'L's */
    caps = ds = hs = ls = 0;
    for (i = 0; i < drawCount; i++) {
        if (draws[i].cap != 0) {
            caps++;
            assert(draws[i].x == 23.0f + 2.0f && draws[i].y == 64.0f &&
                   draws[i].w == 13.0f && draws[i].h == 13.0f);
        } else if (draws[i].part == 2u + (unsigned)('D' - 32)) {
            ds++;
            assert(draws[i].x == 23.0f + 21.0f && draws[i].y == 67.0f);
        } else if (draws[i].part == 2u + (unsigned)('H' - 32)) {
            hs++;
            assert(draws[i].x == 23.0f + 9.0f && draws[i].y == 0.0f);
        } else if (draws[i].part == 2u + (unsigned)('L' - 32)) {
            ls++;
        }
    }
    assert(caps == 1 && ds == 1 && hs == 1 && ls == 2);
    portFamily[0] = portFamily[1] = N64C_INPUT_FAMILY_XBOX;
}

/* A Controller Pak Choice widget (type 8) renders its selecting cursor highlight through cross-screen template
   widgets whose parent chain leaves the Controller Pak tree. Every Image, Gradient, and Text draw inside the
   template child must inherit the Choice widget's quarter part so 16:9 shifts the cursor with its row. */
static void test_pak_choice_cursor_part(void) {
    int seat, i;

    for (seat = 0; seat < 4; seat++) {
        const N64cPakPart expected = n64c_pak_seat_part(seat);
        sm_dldc args = {.alpha = 255, .flags = 0x40, .XScale = 1, .YScale = 1};
        memset(&arena.pakPage, 0, sizeof arena.pakPage);
        memset(arena.quarter, 0, sizeof arena.quarter);
        memset(&arena.quarterGroup, 0, sizeof arena.quarterGroup);
        memset(&arena.pakChoice, 0, sizeof arena.pakChoice);
        memset(&arena.foreignScreenRoot, 0, sizeof arena.foreignScreenRoot);
        memset(&arena.foreignSelGroup, 0, sizeof arena.foreignSelGroup);
        memset(&arena.foreignSelImage, 0, sizeof arena.foreignSelImage);
        memset(&arena.foreignSelGrad, 0, sizeof arena.foreignSelGrad);
        memset(&arena.foreignSelText, 0, sizeof arena.foreignSelText);
        memset(&arena.foreignNormImage, 0, sizeof arena.foreignNormImage);
        memset(&arena.foreignDisImage, 0, sizeof arena.foreignDisImage);

        for (i = 0; i < 4; i++) GUEST_SET(arena.pakPage.players[i].sprite, &arena.quarter[i]);
        GUEST_SET(arena.quarterGroup.parent, &arena.quarter[seat]);
        init_name_node(&arena.pakChoice.node, 8, 12, 40, 80, 11, &arena.quarterGroup, 0);
        GUEST_SET(arena.pakChoice.normal, &arena.foreignNormImage.node);
        GUEST_SET(arena.pakChoice.selected, &arena.foreignSelGroup);
        GUEST_SET(arena.pakChoice.disabled, &arena.foreignDisImage.node);

        /* Cross-screen template group under a foreign screen root (outside pakPage): Image + Gradient + Text. */
        init_name_node(&arena.foreignSelGroup, 1, 90, 60, 80, 11, &arena.foreignScreenRoot, 0);
        GUEST_SET(arena.foreignSelGroup.child, &arena.foreignSelImage.node);
        init_name_node(&arena.foreignSelImage.node, 3, 0, 0, 80, 11, &arena.foreignSelGroup, &arena.foreignSelGrad.node);
        arena.foreignSelImage.image = 42;
        init_name_node(&arena.foreignSelGrad.node, 6, 0, 0, 80, 11, &arena.foreignSelGroup, &arena.foreignSelText.node);
        arena.foreignSelGrad.colors[0] = 0xFFFFFFFFu;
        init_name_node(&arena.foreignSelText.node, 4, 4, 1, 40, 9, &arena.foreignSelGroup, 0);
        arena.foreignSelText.stringId = 1;
        init_name_node(&arena.foreignNormImage.node, 3, 90, 60, 80, 11, &arena.foreignScreenRoot, 0);
        arena.foreignNormImage.image = 41;
        init_name_node(&arena.foreignDisImage.node, 3, 90, 60, 80, 11, &arena.foreignScreenRoot, 0);
        arena.foreignDisImage.image = 40;

        strcpy(arena.text, "S");
        GUEST_SET(g_pakProfileScreenState, &arena.pakPage);

        /* Selected cursor highlight (0x40): Image, Gradient, and Text all receive the quarter's part tag. */
        reset_frame_heap();
        drawCount = pageLoadCount = itemPakCount = 0;
        recordItemPaks = 1;
        Widget_DrawWidget(&arena.pakChoice, args);
        Widget_FlushTextBatches();
        recordItemPaks = 0;
        assert(itemPakCount == 3);
        assert(itemPaks[0] == (unsigned)expected && itemPaks[1] == (unsigned)expected &&
               itemPaks[2] == (unsigned)expected);
        assert(drawCount == 1 && draws[0].pak == (unsigned)expected);

        /* Normal (unselected) and disabled template children also inherit the quarter's part tag. */
        args.flags = 0;
        itemPakCount = 0;
        recordItemPaks = 1;
        Widget_DrawWidget(&arena.pakChoice, args);
        recordItemPaks = 0;
        assert(itemPakCount == 1 && itemPaks[0] == (unsigned)expected);

        args.flags = DISABLED;
        itemPakCount = 0;
        recordItemPaks = 1;
        Widget_DrawWidget(&arena.pakChoice, args);
        recordItemPaks = 0;
        assert(itemPakCount == 1 && itemPaks[0] == (unsigned)expected);

        /* After drawWidgetChoice finishes, a foreign widget outside pakPage must be untagged (N64C_PAK_NONE). */
        args.flags = 0;
        itemPakCount = 0;
        recordItemPaks = 1;
        Widget_DrawWidget(&arena.foreignNormImage, args);
        recordItemPaks = 0;
        assert(itemPakCount == 1 && itemPaks[0] == N64C_PAK_NONE);
        GUEST_SET(g_pakProfileScreenState, 0);
    }
}

/* Pointer hit-testing on Controller Pak rows matches 4:3 directly and applies n64c_pak_part_shift on 16:9 so
   hovering/clicking a row never lands off by one or misses rows shifted into the widened pillar. */
static void test_pak_pointer_hit_4_3_and_16_9(void) {
    sm_dldc args = {.alpha = 255, .flags = 0, .XScale = 1, .YScale = 1};
    const float wideExtend = n64c_pak_extend(4.0f / 3.0f);
    float dx = 0.0f, dy = 0.0f;
    int i;

    memset(&arena.pakPage, 0, sizeof arena.pakPage);
    memset(arena.quarter, 0, sizeof arena.quarter);
    memset(&arena.quarterGroup, 0, sizeof arena.quarterGroup);
    memset(arena.pakRow, 0, sizeof arena.pakRow);
    for (i = 0; i < 4; i++) GUEST_SET(arena.pakPage.players[i].sprite, &arena.quarter[i]);
    GUEST_SET(arena.quarterGroup.parent, &arena.quarter[0]);
    init_name_node(&arena.pakRow[0], 1, 12, 40, 80, 11, &arena.quarterGroup, &arena.pakRow[1]);
    init_name_node(&arena.pakRow[1], 1, 12, 53, 80, 11, &arena.quarterGroup, 0);
    GUEST_SET(g_pakProfileScreenState, &arena.pakPage);
    g_frontendViewportWidth = (s32)N64C_PAK_FRAME_W;
    g_frontendViewportHeight = (s32)N64C_PAK_FRAME_H;
    pointerActive = 1;

    /* 4:3 (extend == 0): rows hit at their unshifted positions. */
    pointerTestPakExtend = 0.0f;
    pointerHitElement = 0;
    pointerTestX = 30.0f; pointerTestY = 45.0f;
    Widget_DrawVisibleSiblings(&arena.pakRow[0], args);
    assert(pointerHitElement == &arena.pakRow[0]);

    pointerHitElement = 0;
    pointerTestX = 30.0f; pointerTestY = 58.0f;
    Widget_DrawVisibleSiblings(&arena.pakRow[0], args);
    assert(pointerHitElement == &arena.pakRow[1]);

    /* 16:9 (extend == 47.33): Quarter 0 shifts left by 23.67 and up by 12.95 (~1 row). */
    assert(n64c_pak_part_shift(N64C_PAK_QUARTER_0, wideExtend, &dx, &dy) == 1);
    pointerTestPakExtend = wideExtend;

    /* Shifted Row 0 (including its left edge inside the widened x < 0 pillar) hits Row 0. */
    pointerHitElement = 0;
    pointerTestX = 12.0f + dx + 5.0f; pointerTestY = 45.0f + dy;
    assert(pointerTestX < 0.0f);
    Widget_DrawVisibleSiblings(&arena.pakRow[0], args);
    assert(pointerHitElement == &arena.pakRow[0]);

    /* Shifted Row 1 (whose visual y = 58 - 12.95 = 45.05 overlaps old Row 0's y!) hits Row 1, not Row 0. */
    pointerHitElement = 0;
    pointerTestX = 12.0f + dx + 5.0f; pointerTestY = 58.0f + dy;
    Widget_DrawVisibleSiblings(&arena.pakRow[0], args);
    assert(pointerHitElement == &arena.pakRow[1]);

    /* Old unshifted Row 0 position does not hit Row 0 once shifted away on 16:9. */
    pointerHitElement = 0;
    pointerTestX = 85.0f; pointerTestY = 45.0f;
    Widget_DrawVisibleSiblings(&arena.pakRow[0], args);
    assert(pointerHitElement == 0);

    /* Sub-frame horizontal clip shifts by dx with the quarter: clicks inside the shifted clip hit, while clicks past
       the shifted clip's right edge are rejected even when inside the widget's unclipped bounds. */
    clipCustom = 1;
    clipCurLeft = 12; clipCurTop = 35; clipCurRight = 60; clipCurBottom = 75;
    pointerHitElement = 0;
    pointerTestX = 30.0f + dx; pointerTestY = 45.0f + dy;
    Widget_DrawVisibleSiblings(&arena.pakRow[0], args);
    assert(pointerHitElement == &arena.pakRow[0]);
    pointerHitElement = 0;
    pointerTestX = 75.0f + dx; pointerTestY = 45.0f + dy;
    Widget_DrawVisibleSiblings(&arena.pakRow[0], args);
    assert(pointerHitElement == 0);

    /* Left-edge-reaching clip (clipCurLeft == 0) on a left quarter opens the outer left edge to -pakExtend on 20:9
       so sliding rows in the outer pillar remain clickable instead of clipping at -pakExtend * 0.5. */
    {
        const float wide209 = n64c_pak_extend((2400.0f / 1080.0f) / (4.0f / 3.0f));
        float dx209 = 0.0f, dy209 = 0.0f;
        assert(n64c_pak_part_shift(N64C_PAK_QUARTER_0, wide209, &dx209, &dy209) == 1);
        pointerTestPakExtend = wide209;
        arena.pakRow[0].x = -30;
        clipCurLeft = 0; clipCurTop = 35; clipCurRight = 90; clipCurBottom = 75;
        pointerHitElement = 0;
        pointerTestX = -20.0f + dx209; pointerTestY = 45.0f + dy209;
        assert(pointerTestX < dx209 && pointerTestX > -wide209);
        Widget_DrawVisibleSiblings(&arena.pakRow[0], args);
        assert(pointerHitElement == &arena.pakRow[0]);
        arena.pakRow[0].x = 12;
        pointerTestPakExtend = wideExtend;
    }
    clipCustom = 0;

    /* Sliding left-quarter text with x < 0 on 20:9 is NOT culled at x = 0 and emits +N64C_PAK_SLIDE_BIAS with
       N64C_PAK_PART_BIASED_FLAG; on 4:3 (extend == 0) it stays culled at x = 0 with zero bias. */
    {
        const float wide209 = n64c_pak_extend((2400.0f / 1080.0f) / (4.0f / 3.0f));
        const int savedEnhanced = enhancedMenus;
        enhancedMenus = 1;
        pointerActive = 0;
        memset(&arena.prompt, 0, sizeof arena.prompt);
        init_name_node(&arena.prompt.node, 4, -28, 40, 60, 12, &arena.quarterGroup, 0);
        GUEST_SET(arena.prompt.text, arena.text);
        arena.prompt.stringId = -1;
        arena.prompt.font = 0;
        arena.prompt.style = 0;
        arena.prompt.align = 0;
        strcpy(arena.text, "ACCESS");

        /* 20:9 wide: negative-x glyphs are emitted with +N64C_PAK_SLIDE_BIAS and N64C_PAK_PART_BIASED_FLAG. */
        pointerTestPakExtend = wide209;
        reset_frame_heap();
        drawCount = pageLoadCount = 0;
        Widget_DrawWidget(&arena.prompt, args);
        Widget_FlushTextBatches();
        assert(drawCount == 6);
        assert(draws[0].pak == (N64C_PAK_QUARTER_0 | N64C_PAK_PART_BIASED_FLAG));
        assert(draws[0].x == -28.0f + N64C_PAK_SLIDE_BIAS);

        /* 4:3 (extend == 0): glyphs completely left of x = 0 are culled and none are biased. */
        pointerTestPakExtend = 0.0f;
        reset_frame_heap();
        drawCount = pageLoadCount = 0;
        Widget_DrawWidget(&arena.prompt, args);
        Widget_FlushTextBatches();
        assert(drawCount < 6);
        for (i = 0; i < drawCount; i++) {
            assert(draws[i].pak == N64C_PAK_QUARTER_0);
        }
        enhancedMenus = savedEnhanced;
    }

    pointerActive = 0;
    pointerTestPakExtend = 0.0f;
    g_frontendViewportWidth = 320;
    g_frontendViewportHeight = 240;
    GUEST_SET(g_pakProfileScreenState, 0);
}

int main(void) {
    const char *known = "HELLO MONKEY";
    /* Sorted by glyph id: ' ' 'E' 'E' 'H' 'K' 'L' 'L' 'M' 'N' 'O' 'O' 'Y'. */
    const char *sorted = " EEHKLLMNOOY";
    int i, n = (int)strlen(known);
    float penX;
    int distinctPages = 0;

    assert(sizeof(TextSprite) == 24);
    g_displayListCursor.gword = GUEST_BASE + 0x10;
    for (i = 0; i < 147; i++) {
        arena.font.glyphs[i].width = (s8)(4 + i % 5);
        arena.font.glyphs[i].height = 8;
    }
    draw_string(known);
    /* One draw per glyph: a wrong sprite stride after the first draw loses the rest of a page. */
    assert(drawCount == n);
    for (i = 0; i < n; i++) {
        assert(draws[i].part == 2u + (unsigned)(sorted[i] - 32));
        assert(draws[i].h == 8 && draws[i].color == 0xFFFFFFFFu);
        assert(draws[i].w == (float)arena.font.glyphs[sorted[i] - 32].width);
        if (i == 0 || sorted[i] != sorted[i - 1]) distinctPages++;
    }
    assert(pageLoadCount == distinctPages);
    for (i = 1; i < pageLoadCount; i++) assert(pageLoads[i] > pageLoads[i - 1]);
    /* The pen advance: the only 'M' is string index 6, so it sits after six glyphs plus their spacing. */
    penX = 10;
    for (i = 0; i < 6; i++) penX += (float)(arena.font.glyphs[known[i] - 32].width + 1);
    for (i = 0; i < drawCount; i++) {
        if (draws[i].part == 2u + 'M' - 32) {
            assert(draws[i].x == penX);
        }
    }
    draw_string_flags("TAG LIMIT", DISABLED);
    assert(drawCount == 9 && lastStyle == 0);
    for (i = 0; i < drawCount; i++) assert(draws[i].color == 0xFFE8DABCu);
    pauseRoot = 1;
    draw_string_flags("SKIP MAP", DISABLED);
    assert(drawCount == 8 && lastStyle == 0);
    for (i = 0; i < drawCount; i++) assert(draws[i].color == 0xA0E8DABCu);
    pauseRoot = 0;

    /* NODE_SLIDER_TEXT draws every glyph in one light body colour at any fill: 0%, 30%, 50%, 98% and 100%. The glyph
     * outline is black, so a dark tint made the body and outline one black block. */
    {
        const u32 bodyColor = 0xFFFFF2D0u;
        static const struct { const char *text; s16 bar; int glyphs; } cases[] = {
            {"0%", 0, 2}, {"30%", 19, 3}, {"50%", 32, 3}, {"98%", 62, 3}, {"100%", 64, 4},
        };
        int c;
        for (c = 0; c < 5; c++) {
            draw_slider_pct(cases[c].text, cases[c].bar);
            assert(drawCount == cases[c].glyphs);
            for (i = 0; i < drawCount; i++) assert(draws[i].color == bodyColor);
        }
        /* The percent text is drawn at 72 percent of the font's size, so it stays clear of the bar's borders; the
         * same string as plain text keeps the full size. */
        {
            f32 plainH[4];
            draw_string_flags("50%", 0);
            assert(drawCount == 3);
            for (i = 0; i < 3; i++) plainH[i] = draws[i].h;
            draw_slider_pct("50%", 32);
            assert(drawCount == 3);
            for (i = 0; i < 3; i++) {
                assert(plainH[i] > 0.0f);
                assert(draws[i].h > plainH[i] * 0.71f && draws[i].h < plainH[i] * 0.73f);
            }
            /* The smaller text stays centred in the bar's own box: its span's middle is the box's middle. */
            {
                f32 left = draws[0].x, right = draws[0].x + draws[0].w, middle, boxMiddle;
                for (i = 1; i < 3; i++) {
                    if (draws[i].x < left) left = draws[i].x;
                    if (draws[i].x + draws[i].w > right) right = draws[i].x + draws[i].w;
                }
                middle = (left + right) * 0.5f;
                boxMiddle = (f32)(arena.sliderParent.x + arena.sliderLabel.node.x) + arena.sliderLabel.node.width * 0.5f;
                assert(middle > boxMiddle - 2.0f && middle < boxMiddle + 2.0f);
            }
        }
    }

    /* A widget the pause screen tagged WIDGET_FLAG_FULL_TARGET draws across the whole target with the full-wide range;
     * an untagged widget of the same colour and size never does, and nothing does with Enhanced Menus off. */
    {
        WidgetLayout box = {.alpha = 255, .flags = VISIBLE | 1, .x = 91, .y = 73,
                            .width = 101, .height = 76, .scaleX = 1, .scaleY = 1,
                            .colors = {0xC8000000u, 0xC8000000u, 0xC8000000u, 0xC8000000u}};
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        GUEST_SET(g_currentTaskFrame, &arena.frame);
        arena.frame.commands = GUEST_BASE;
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
        assert(gradXs[0] == 0 && gradYs[0] == 0 &&
               gradWs[0] == (f32)(g_frontendViewportWidth + 1) &&
               gradHs[0] == (f32)(g_frontendViewportHeight + 1));
        assert(gradXs[1] == 91 && gradYs[1] == 73 && gradWs[1] == 101 && gradHs[1] == 76 &&
               gradCs[1] == (((u32)(127 * 0x72 / 255)) << 24) &&
               gradBottomCs[1] == (((u32)(127 * 0x94 / 255)) << 24));
        /* Opaque black bottom cutout backing gradients ending at g_frontendViewportHeight - 1 (row 220 of 222) extend
         * cleanly to g_frontendViewportHeight (row 221, height +1) under Enhanced Menus with zero bottom stone strip. */
        {
            static const struct { s16 x, y, w, h; } bottomBars[] = {
                {84, 201, 215, 20}, {17, 206, 67, 15}, {0, 201, 17, 20},
            };
            g_frontendViewportWidth = 283;
            g_frontendViewportHeight = 221;
            clipCustom = 1;
            clipCurLeft = 0; clipCurTop = 0; clipCurRight = 283; clipCurBottom = 220;
            for (i = 0; i < 3; ++i) {
                WidgetLayout bar = {.alpha = 255, .flags = VISIBLE, .x = bottomBars[i].x, .y = bottomBars[i].y,
                                    .width = bottomBars[i].w, .height = bottomBars[i].h, .scaleX = 1, .scaleY = 1,
                                    .colors = {0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u}};
                enhancedMenus = 1;
                gradDrawCount = 0;
                clipUsedBottom = -1;
                Widget_DrawGradientWidget(&bar, args);
                assert(gradDrawCount == 1 && gradX == bottomBars[i].x && gradY == bottomBars[i].y &&
                       gradW == bottomBars[i].w && gradH == bottomBars[i].h + 1 &&
                       clipUsedBottom == 221 && clipCurBottom == 220);
                enhancedMenus = 0;
                gradDrawCount = 0;
                clipUsedBottom = -1;
                Widget_DrawGradientWidget(&bar, args);
                assert(gradDrawCount == 1 && gradH == bottomBars[i].h && clipUsedBottom == 220);
            }
            /* Non-opaque-black or non-bottom-edge gradients keep their exact archive height. */
            enhancedMenus = 1;
            {
                WidgetLayout tinted = {.alpha = 255, .flags = VISIBLE, .x = 84, .y = 201, .width = 215, .height = 20,
                                       .scaleX = 1, .scaleY = 1,
                                       .colors = {0xC8000000u, 0xC8000000u, 0xC8000000u, 0xC8000000u}};
                gradDrawCount = 0;
                Widget_DrawGradientWidget(&tinted, args);
                assert(gradDrawCount == 1 && gradH == 20);
                WidgetLayout higher = {.alpha = 255, .flags = VISIBLE, .x = 17, .y = 201, .width = 67, .height = 6,
                                       .scaleX = 1, .scaleY = 1,
                                       .colors = {0xFF000000u, 0xFF000000u, 0xFF000000u, 0xFF000000u}};
                gradDrawCount = 0;
                Widget_DrawGradientWidget(&higher, args);
                assert(gradDrawCount == 1 && gradH == 6);
            }
            clipCustom = 0;
            g_frontendViewportWidth = 320;
            g_frontendViewportHeight = 240;
        }
        enhancedMenus = 0;
    }

    /* Metallic frame edges are reported only by archive image id (2, 3, 6), never by size or position. */
    {
        extern void Widget_DrawImageWidget(WidgetFrontendDrawImageWidget *, sm_dldc);
        union { WidgetLayout lay; WidgetFrontendDrawImageWidget img; } w = {
            .lay = {.alpha = 255, .flags = VISIBLE, .x = 2, .y = 2,
                    .width = 100, .height = 217, .scaleX = 1, .scaleY = 1}
        };
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        drawCount = 0;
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
        /* Under Rev 4 Container layout, metallic rails keep their authentic archive geometry and emit semantic roles
         * so the presenter locks them directly into the solved Container rails without vertical stretch hacks. */
        enhancedMenus = 1;
        g_frontendViewportWidth = 283;
        g_frontendViewportHeight = 221;
        clipCustom = 1;
        clipCurLeft = 0; clipCurTop = 2; clipCurRight = 283; clipCurBottom = 218;
        w.lay.x = 2; w.lay.y = 2; w.lay.width = 100; w.lay.height = 217;
        w.img.image = N64C_MENU_FRAME_IMAGE_LEFT;
        roleLast = 0;
        Widget_DrawImageWidget(&w.img, args);
        assert(imgRectY == 2 && imgRectH == 217.0f && roleLast == 2u && roleNow == 0u);
        assert(clipCurTop == 2 && clipCurBottom == 218);
        w.lay.x = 182; w.img.image = N64C_MENU_FRAME_IMAGE_RIGHT_WIDE;
        roleLast = 0;
        Widget_DrawImageWidget(&w.img, args);
        assert(imgRectY == 2 && imgRectH == 217.0f && roleLast == 3u && roleNow == 0u);
        w.lay.x = 264; w.lay.width = 26; w.lay.height = 209; w.img.image = N64C_MENU_FRAME_IMAGE_RIGHT_NARROW;
        roleLast = 0;
        Widget_DrawImageWidget(&w.img, args);
        assert(imgRectY == 2 && imgRectH == 209.0f && roleLast == 3u && roleNow == 0u);
        w.lay.x = 10; w.lay.y = 12; w.lay.width = 40; w.lay.height = 30; w.img.image = 99;
        roleLast = 0;
        Widget_DrawImageWidget(&w.img, args);
        assert(imgRectY == 12 && imgRectH == 30 && roleLast == 0u && roleNow == 0u);
        clipCustom = 0;
        g_frontendViewportWidth = 320;
        g_frontendViewportHeight = 240;
        enhancedMenus = 0;
    }

    /* The menu code tags the rock and its inset draws by archive image id (1 and 7), with the rows the widget covers. */
    {
        extern void Widget_DrawImageWidget(WidgetFrontendDrawImageWidget *, sm_dldc);
        union { WidgetLayout lay; WidgetFrontendDrawImageWidget img; } w = {
            .lay = {.alpha = 255, .flags = VISIBLE, .x = 0, .y = 18,
                    .width = 284, .height = 183, .scaleX = 1, .scaleY = 1}
        };
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        artCalls = 0;
        underlayEverOn = 0;
        w.img.image = N64C_NATIVE_MENU_ART_ROCK_IMAGE;
        Widget_DrawImageWidget(&w.img, args);
        assert(artCalls == 1 && artImage == N64C_NATIVE_MENU_ART_ROCK_IMAGE && artTop == 18 && artBottom == 201 &&
               artAlpha == 255);
        /* The rock draw asks for the inset to fill its window at the window's texel, and the request ends with it. */
        assert(underlayEverOn == 1 && underlayNow == 0 && underlayX == 18 && underlayY == 110);
        /* The inset is baked into the rock: its own widget draws nothing, so the wallpaper is one image. */
        args.alpha = 128;
        w.lay.x = 18; w.lay.y = 128; w.lay.width = 67; w.lay.height = 73;
        w.img.image = N64C_NATIVE_MENU_ART_INSET_IMAGE;
        imgRectY = imgRectH = 0;
        Widget_DrawImageWidget(&w.img, args);
        assert(artCalls == 1 && imgRectY == 0 && imgRectH == 0);
        /* Under Rev 4 Container layout, rails sit crisply against the obsidian vignette with zero black edge fade
         * and carry their semantic N64C_MENU_ROLE_* tag. */
        {
            static const struct { int image; unsigned role; } rails[] = {
                {N64C_MENU_FRAME_IMAGE_LEFT, 2u},
                {N64C_MENU_FRAME_IMAGE_RIGHT_WIDE, 3u},
                {N64C_MENU_FRAME_IMAGE_RIGHT_NARROW, 3u},
                {8, 4u},
                {99, 0u},
            };
            int r;
            for (r = 0; r < 5; r++) {
                fadeLast = 0;
                roleLast = 0;
                w.lay.x = 0; w.lay.y = 0; w.lay.width = 26; w.lay.height = 209;
                w.img.image = rails[r].image;
                Widget_DrawImageWidget(&w.img, args);
                assert(fadeLast == 0 && fadeNow == 0 && roleLast == rails[r].role && roleNow == 0);
            }
        }
    }

    /* The divider bar's yellow triangle medallions (100 and 101) render directly as authentic ROM archive textures,
     * never replaced by a white keyboard/gamepad steel cap. */
    {
        extern void Widget_DrawImageWidget(WidgetFrontendDrawImageWidget *, sm_dldc);
        union { WidgetLayout lay; WidgetFrontendDrawImageWidget img; } w = {
            .lay = {.alpha = 255, .flags = VISIBLE, .x = 30, .y = 40,
                    .width = 11, .height = 13, .scaleX = 1, .scaleY = 1}
        };
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        int ids[2] = {N64C_MENU_IMAGE_CUP_LEFT, N64C_MENU_IMAGE_CUP_RIGHT};
        for (i = 0; i < 2; i++) {
            reset_frame_heap();
            drawCount = 0;
            w.img.image = ids[i];
            Widget_DrawImageWidget(&w.img, args);
            assert(drawCount == 0);
        }
        w.lay.x = 64; w.lay.y = 105;
        w.img.image = 99;
        reset_frame_heap();
        drawCount = 0;
        Widget_DrawImageWidget(&w.img, args);
        assert(drawCount == 0);
    }

    /* A named input in a text widget ("PRESS A") draws its steel cap into the display list, at this widget's place in
     * the walk: its quad is drawn when the widget is, ahead of the text the flush draws later, and the widget names it
     * as its own item part. Nothing else is queued, so whatever the menu draws after the walk (the whoosh) covers it. */
    markId = 1; markGlyph = 1; markFrom = 6; markTo = 7;
    draw_string("PRESS A");
    assert(drawCount == 1 + 6); /* the cap, then "PRESS " */
    assert(draws[0].part == 1u && draws[0].cap != 0);
    assert(draws[0].last > draws[0].first);
    assert(draws[0].cap->format == 5 && draws[0].cap->width == 24 && draws[0].cap->height == 26);
    assert(draws[0].cap->stride == 24 && draws[0].cap->rows == 26 && draws[0].cap->size == 24 * 26 * 2);
    assert(((const u8 *)n64c_guest_pointer(draws[0].cap->data))[0] == 0x5A);
    assert(draws[0].color == 0xFFFFFFFFu);
    assert(draws[0].h == 8); /* the cap fits the height of the text line */
    for (i = 1; i < drawCount; i++) assert(draws[i].part >= 2u && !draws[i].cap);
    assert(draws[0].w == draws[0].h * 12.0f / 13.0f);

    /* The cap takes the place of the words it replaces and no more. In "PRESS THE A BUTTON" the cap follows "PRESS THE "
     * with the one glyph spacing, and the line, cap included, is centred in its widget: no blank stretch the size of
     * the replaced words is left in front of the cap. */
    {
        const char *line = "PRESS THE A BUTTON";
        const int from = 10, preLen = 10; /* "PRESS THE " is ten glyphs */
        const f32 spacing = 1.0f, capW = 8.0f * 12.0f / 13.0f;
        f32 preWidth = 0, left = 1e9f, right = -1e9f, capX = 0, capRight = 0, lastPreEnd = 0;
        int k;
        markId = 1; markGlyph = 1; markFrom = from; markTo = 18;
        centerText = 1;
        draw_string(line);
        centerText = 0;
        for (k = 0; k < preLen; k++) preWidth += arena.font.glyphs[line[k] - 32].width + (k ? spacing : 0.0f);
        for (k = 0; k < drawCount; k++) {
            if (draws[k].x < left) left = draws[k].x;
            if (draws[k].x + draws[k].w > right) right = draws[k].x + draws[k].w;
            if (draws[k].cap) { capX = draws[k].x; capRight = draws[k].x + draws[k].w; }
            else if (draws[k].x + draws[k].w > lastPreEnd) lastPreEnd = draws[k].x + draws[k].w;
        }
        assert(draws[0].cap != 0 && capW == draws[0].w);
        assert(capX == lastPreEnd + spacing); /* the cap follows the last glyph by the glyph spacing */
        assert(capRight == right); /* the cap ends the line */
        assert(right - left == preWidth + spacing + capW);
        /* The line is centred in the widget box x 10..210 (n64c_text_left rounds the room once). */
        assert(left == 10 + (int)(((200 - (int)(preWidth + spacing + capW)) + 1) / 2));

        /* A left-positioned prompt uses the original text run as its alignment box. */
        draw_string(line);
        assert(draws[0].cap && drawCount == preLen + 1);
        left = draws[1].x;
        for (k = 2; k < drawCount; ++k) if (draws[k].x < left) left = draws[k].x;
        right = draws[0].x + draws[0].w;
        assert((int)(left + right + 0.5f) == 2 * 10 + Node_MeasureTextPrefix(0, (u8 *)arena.text, markTo));
    }

    /* Screen 25's "PRESS THE 'A' BUTTON": the cap replaces the name only. A keyboard key reads KEY in place of BUTTON
     * ("PRESS THE ENTER KEY"), a pad button keeps BUTTON, and a language with no key word keeps its own word. */
    {
        const char *line = "PRESS THE 'A' BUTTON";
        int k, keys, bees;
        markId = 1; markGlyph = N64C_PROMPT_CONFIRM; markFrom = 10; markTo = 13;
        markWordFrom = 14; markWordTo = 20; markKeyWord = "KEY";
        menuNoun = N64C_PROMPT_NOUN_KEY;
        draw_string(line);
        for (k = keys = bees = 0; k < drawCount; k++) {
            keys += draws[k].part == 2u + (unsigned)('K' - 32);
            bees += draws[k].part == 2u + (unsigned)('B' - 32);
        }
        assert(drawCount == 1 + 10 + 4); /* the cap, "PRESS THE " and " KEY" */
        assert(draws[0].cap != 0 && keys == 1 && bees == 0);
        menuNoun = N64C_PROMPT_NOUN_BUTTON;
        draw_string(line);
        for (k = keys = bees = 0; k < drawCount; k++) {
            keys += draws[k].part == 2u + (unsigned)('K' - 32);
            bees += draws[k].part == 2u + (unsigned)('B' - 32);
        }
        assert(drawCount == 1 + 10 + 7); /* the cap, "PRESS THE " and " BUTTON" */
        assert(draws[0].cap != 0 && keys == 0 && bees == 1);
        menuNoun = N64C_PROMPT_NOUN_KEY;
        markKeyWord = NULL;
        draw_string(line);
        assert(drawCount == 1 + 10 + 7); /* no key word: the button word stays */
        /* A word that does not lie in its line is a stop, and the line keeps its word. */
        markKeyWord = "KEY"; markWordTo = 40;
        stoppedFor = 0;
        draw_string(line);
        assert(stoppedFor && drawCount == 1 + 10 + 7);
        stoppedFor = 0;
        markWordFrom = markWordTo = 0; markKeyWord = NULL;
    }

    /* Screen 25 inline keycap trailing gap: wider caps (kb_enter = 28x13) and narrow caps (n64_a = 13x13) keep clean
     * breathing room before proceeding text (" KEY" / " BUTTON") even under tight or negative letter spacing, and both
     * centered (Quickmatch notice) and left-anchored (standard cartridge Screen 25) runs stay balanced. */
    {
        const char *line = "PRESS THE 'A' BUTTON";
        const f32 spaceW = (f32)arena.font.glyphs[' ' - 32].width;
        static const short spacings[] = {1, 0, -1};
        int si;
        markId = 1; markGlyph = N64C_PROMPT_CONFIRM; markFrom = 10; markTo = 13;
        markWordFrom = 14; markWordTo = 20; markKeyWord = "KEY";
        for (si = 0; si < 3; si++) {
            const short sp = spacings[si];
            f32 enterGap, n64Gap;
            letterSpacing = sp;

            /* Centered Screen 25 with ENTER keycap ("PRESS THE [ENTER] KEY"). */
            menuCapIcon = "kb_enter";
            menuNoun = N64C_PROMPT_NOUN_KEY;
            centerText = 1;
            draw_string(line);
            {
                f32 left = 1e9f, right = -1e9f, capRight = 0.0f, keyX = 1e9f;
                int k;
                for (k = 0; k < drawCount; k++) {
                    if (draws[k].x < left) left = draws[k].x;
                    if (draws[k].x + draws[k].w > right) right = draws[k].x + draws[k].w;
                    if (draws[k].cap) capRight = draws[k].x + draws[k].w;
                    else if (draws[k].part == 2u + (unsigned)('K' - 32)) keyX = draws[k].x;
                }
                enterGap = keyX - capRight;
                assert(draws[0].cap != 0);
                /* Exact advance from cap right edge to 'K': spacing + trailGap(28, sp) + spaceW + spacing. */
                assert(enterGap == (f32)sp + (f32)n64c_steel_cap_trail_gap_for_width(28, sp) + spaceW + (f32)sp);
                assert(enterGap >= spaceW + 2.0f);
                /* Symmetrically centered inside widget box x 10..210 (within 1 px rounding). */
                assert((left - 10.0f) - (210.0f - right) >= -1.5f && (left - 10.0f) - (210.0f - right) <= 1.5f);
            }

            /* Left-anchored Screen 25 with ENTER keeps original run midpoint. */
            centerText = 0;
            draw_string(line);
            {
                f32 left = 1e9f, right = -1e9f;
                int k;
                const char *named = "PRESS THE 'A' KEY";
                for (k = 0; k < drawCount; k++) {
                    if (draws[k].x < left) left = draws[k].x;
                    if (draws[k].x + draws[k].w > right) right = draws[k].x + draws[k].w;
                }
                assert((int)(left + right + 0.5f) ==
                       2 * 10 + Node_MeasureTextPrefix(0, (u8 *)named, (s32)strlen(named)));
            }

            /* Centered Screen 25 with N64 A cap ("PRESS THE [A] BUTTON"): narrower cap gets smaller trail gap than ENTER. */
            menuCapIcon = "n64_a";
            menuNoun = N64C_PROMPT_NOUN_BUTTON;
            centerText = 1;
            draw_string(line);
            {
                f32 capRight = 0.0f, btnX = 1e9f;
                int k;
                for (k = 0; k < drawCount; k++) {
                    if (draws[k].cap) capRight = draws[k].x + draws[k].w;
                    else if (draws[k].part == 2u + (unsigned)('B' - 32)) btnX = draws[k].x;
                }
                n64Gap = btnX - capRight;
                assert(n64Gap == (f32)sp + (f32)n64c_steel_cap_trail_gap_for_width(13, sp) + spaceW + (f32)sp);
                assert(enterGap > n64Gap);
            }
        }
        letterSpacing = 1;
        menuCapIcon = NULL;
        menuNoun = N64C_PROMPT_NOUN_KEY;
        centerText = 0;
        markWordFrom = markWordTo = 0; markKeyWord = NULL;
    }

    /* Only a string the table marks becomes a prompt: the same words under another id stay words, whatever they say. */
    markId = 2;
    promptIcons = 0;
    draw_string("PRESS A");
    assert(drawCount == 7 && promptIcons == 0);
    for (i = 0; i < drawCount; i++) assert(!draws[i].cap);

    /* A connector the table marks is left out, at the front or at the back of the string, wherever the widget stands.
     * An "=" at the row the old rule looked at, in a string with no mark, is drawn. */
    markId = 1; markGlyph = N64C_MARK_CONNECTOR; markFrom = 0; markTo = 2;
    draw_string("= SKINS");
    assert(drawCount == 5);
    markFrom = 5; markTo = 7;
    draw_string("SKINS =");
    assert(drawCount == 5);
    markFrom = 0; markTo = 1;
    draw_string("=PREDEFINITA");
    assert(drawCount == 11);
    markId = -1;
    draw_string("= SKINS");
    assert(drawCount == 7);
    {
        union { WidgetLayout layout; TextWidget text; } row;
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        memset(&row, 0, sizeof row);
        row.layout = (WidgetLayout){.alpha = 255, .flags = VISIBLE, .x = 30, .y = 108,
                                    .width = 100, .height = 10, .scaleX = 1, .scaleY = 1};
        row.text.stringId = 1;
        strcpy(arena.text, "= SKINS");
        reset_frame_heap();
        drawCount = pageLoadCount = 0;
        Widget_DrawTextWidget(&row.text, args);
        Widget_FlushTextBatches();
        assert(drawCount == 7);
    }
    /* A mark that does not lie in its text is a stop, and the text is drawn whole. */
    markId = 1; markGlyph = N64C_MARK_CONNECTOR; markFrom = 5; markTo = 40;
    stoppedFor = 0;
    draw_string("SKINS =");
    assert(stoppedFor && drawCount == 7);
    markId = 1; markGlyph = N64C_MARK_CONNECTOR; markFrom = 2; markTo = 4;
    stoppedFor = 0;
    draw_string("SKINS =");
    assert(stoppedFor && drawCount == 7);
    stoppedFor = 0;
    markId = -1;

    /* A Game Bindings cell with a bound input draws its cap the same way, centred or aligned in the cell, and scales
     * with the panel transform. Drawing 16 caps in one frame must fit in the frontend frame heap without underflow. */
    cellBound = 1;
    memset(&boundCell, 0, sizeof boundCell);
    boundCell.icon[0] = 'c';
    draw_string("LEFT");
    assert(drawCount == 1 && draws[0].cap != 0 && draws[0].part == 1u);
    assert(draws[0].w == 20.0f && draws[0].h == 13.0f);
    reset_frame_heap();
    draw_string_scale("LEFT", 0, 0.5f);
    assert(drawCount == 1 && draws[0].w == 10.0f && draws[0].h == 6.5f);
    reset_frame_heap();
    for (i = 0; i < 16; i++) {
        draw_string_scale("LEFT", 0, 1.0f);
        assert(drawCount == 1 && draws[0].cap != 0);
        assert(draws[0].cap->size == 40 * 26 * 2);
    }
    assert(FRAME_HEAP_BYTES - frameHeapHigh < 40000u);
    /* The focused cell wears the Player Stats brackets: four corners of two gold arms each, at the cursor's pulse
     * alpha, around the cap it still draws. */
    reset_frame_heap();
    cellFocused = 1;
    gradDrawCount = 0;
    draw_string("LEFT");
    assert(gradDrawCount == 8 && drawCount == 1 && draws[0].cap != 0);
    for (i = 0; i < 8; i++) assert(gradCs[i] == ((220u << 24) | 0xFFA800u) && gradBottomCs[i] == gradCs[i]);
    assert(gradYs[0] == gradYs[2] && gradYs[0] < gradYs[4] && gradXs[0] < gradXs[2]); /* top left, top right, bottom */
    assert(gradXs[0] < draws[0].x); /* the left brackets sit outside the cell the cap starts in */
    {
        /* A cell that gives its right end to the [X] keeps the [X] inside its brackets: the right corners move out. */
        const f32 left = gradXs[0], right = gradXs[2];
        reset_frame_heap();
        cellFocusExtend = 10;
        gradDrawCount = 0;
        draw_string("LEFT");
        assert(gradDrawCount == 8 && gradXs[0] == left && gradXs[2] == right + 10.0f);
        cellFocusExtend = 0;
    }
    cellFocused = 0;
    gradDrawCount = 0;
    draw_string("LEFT");
    assert(gradDrawCount == 0);
    cellBound = 0;

    /* Vertically centered text in an odd-height widget box snaps to a whole menu pixel row and
     * Widget_FlushTextBatches tags the flushed display list range as menu font commands. */
    {
        union { TestSliderNode node; TextWidget text; } row;
        sm_dldc args = {.alpha = 255, .XScale = 1, .YScale = 1};
        memset(&row, 0, sizeof row);
        row.node.alpha = 255;
        row.node.flags = VISIBLE;
        row.node.x = 10;
        row.node.y = 10;
        row.node.width = 40;
        row.node.height = 12; /* area.third = 10, area.fourth = 21 -> raw centered y = 11.5 -> snaps to 12 */
        row.node.scaleX = 1.0f;
        row.node.scaleY = 1.0f;
        row.text.align = 4;
        row.text.stringId = 1;
        strcpy(arena.text, "OK");
        reset_frame_heap();
        drawCount = pageLoadCount = 0;
        menuFontCount = 0;
        menuFontBegin = menuFontEnd = 0;
        arena.frame.commands = GUEST_BASE;
        GUEST_SET(g_currentTaskFrame, &arena.frame);
        GUEST_SET(g_displayListCursor, &arena.low[8]);
        Widget_DrawTextWidget(&row.text, args);
        Widget_FlushTextBatches();
        assert(drawCount == 2);
        assert(draws[0].y == 12.0f && draws[1].y == 12.0f);
        assert(menuFontCount == 1 && menuFontBegin == &arena.low[8] && menuFontEnd > menuFontBegin);
    }

    test_pak_prompt_per_player();
    test_pak_name_entry_indicators();
    test_pak_page_parts();
    test_pak_choice_cursor_part();
    test_pak_pointer_hit_4_3_and_16_9();
    puts("frontend_text_guest64 ok");
    return 0;
}
