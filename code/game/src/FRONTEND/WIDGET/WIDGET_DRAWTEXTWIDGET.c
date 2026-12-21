#include "PORT/VALUE_BITS.H"
#include "include_asm.h"
#include "COMMON/NODERECAT2A8.H"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/EFFECTRENDER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/RECTANGLE_DRAW.H"
#include "FRONTEND/TEXT_RENDER.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "COMMON/SLOTRECATCV1.H"
#include "COMMON/WIDGETRECAT34.H"
#include "COMMON/TEXTURE.H"
#include "TYPES.H"
#include "FRONTEND/WIDGET_DRAWTEXTWIDGET.H"
#include "FRONTEND/FRONTEND_OPENRESOURCEARCHIVE.H"
#include "MENU/GFX/COMBINE_CONFIGUREPRIMITIVERENDERFLAGS.H"
#include "MATH/N64_ENG.H"
#include "MATH/SMOS_INVOKEWIDGETCALLBACK.H"
#include "FRONTEND/NODE_GETIMAGETEXTURE.H"
#include "ui/n64c_hud.h"
#include "ui/n64c_textmeasure.h"
#include "ui/n64c_menu_pointer.h"
#include "COMMON/DISPLAY.H"
#include "COMMON/GFX.H"
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 26
extern Gfx *g_displayListCursor;
#endif
extern int n64c_menu_pause_root(void);
extern int n64c_menu_title_rock_backdrop(void);
extern int n64c_menu_solid_backdrop(void);
extern int n64c_menu_in_pause(void);
extern int n64c_menu_rock_backdrop(void);
extern int n64c_enhanced_menus(void);
#include "ui/n64c_prompt_marks.h"
/* The mark of the string the menu serves for a string id (n64c_prompt_marks.h), 0 when it has none. */
extern int n64c_frontend_mark(int string_id, N64cPromptMark *out);
#include "PORT/NATIVE_OPTIONS.H"
#include "PORT/NATIVE_SPAN.H"
#include "ui/n64c_pak_part.h"
#include "ui/n64c_panel_shadow.h"
#include "ui/n64c_panel_frame.h"
static int drawingSelection;
static const void *textOwner[16]; /* one owner per batch through the glyph sort */
static u8 textPart[16]; /* the Controller Pak page part of each batch's widget (n64c_pak_part.h), selection included */
static N64cPakPart choicePakPart; /* inherited Controller Pak part while drawing a Choice widget's template child */
/* The node flag of the percent text inside a slider's bar (NODE_SLIDER_TEXT of the options screens) and how much of the
 * font's height it takes: the text stays clear of the bar's top and bottom borders. */
enum { NODE_FLAG_SLIDER_TEXT = 0x2000 };
#define WIDGET_SLIDER_TEXT_SCALE 0.72f

/* The rock art has a window cut out of its lower left for the inset art. widgetBakeRockInset(1) makes the next native
 * image draw fill that window from the inset, so the rock is one whole picture; (0) ends it. The window's top left is
 * the inset's place on the menu surface, in the rock's own texels (the rock starts at menu row 18). */
enum { WIDGET_ROCK_WINDOW_X = 18, WIDGET_ROCK_WINDOW_Y = 128 - 18 };
#if __SIZEOF_POINTER__ > 4
extern void Combine_SetNativeImageUnderlay(void *under, int texelX, int texelY);
#endif
/* Under the Rev 4 Container architecture, rails sit cleanly against the Deep Obsidian Vignette backdrop with full
 * gunmetal detail, rivets and medallion visible (no 50% black edge fade eating the rail). */
static unsigned widgetFrameFadeEdges(int image) {
    (void)image;
    return 0;
}
/* Semantic menu role (N64C_MENU_ROLE_*) carried on native texture rectangles so the presenter places rock strictly
 * inside the glass and locks rails to the Container solver with zero heuristics. */
static unsigned widgetImageMenuRole(int image) {
    if (image == N64C_NATIVE_MENU_ART_ROCK_IMAGE) {
        return 1u; /* N64C_MENU_ROLE_ROCK */
    }
    if (image == N64C_MENU_FRAME_IMAGE_LEFT) {
        return 2u; /* N64C_MENU_ROLE_RAIL_LEFT */
    }
    if (image == N64C_MENU_FRAME_IMAGE_RIGHT_WIDE || image == N64C_MENU_FRAME_IMAGE_RIGHT_NARROW) {
        return 3u; /* N64C_MENU_ROLE_RAIL_RIGHT */
    }
    if (image == 8 || image == 9 || image == 15 || image == 16) {
        return 4u; /* N64C_MENU_ROLE_GLASS_PANEL: curved/straight scanline glass bezel strips */
    }
    return 0u;
}
#if __SIZEOF_POINTER__ > 4
extern void Combine_SetNativeImageEdgeFade(unsigned edges);
extern void Combine_SetNativeImageRole(unsigned role);
extern void Combine_RegisterMedallionBarTexture(void *texPtr);
#endif
static void widgetFadeFrameEdges(int image) {
#if __SIZEOF_POINTER__ > 4
    Combine_SetNativeImageEdgeFade(widgetFrameFadeEdges(image));
    Combine_SetNativeImageRole(widgetImageMenuRole(image));
#else
    (void)widgetFrameFadeEdges(image);
    (void)widgetImageMenuRole(image);
#endif
}
static void widgetBakeRockInset(int on) {
#if __SIZEOF_POINTER__ > 4
    s32 inset = on ? Node_GetImageTexture(N64C_NATIVE_MENU_ART_INSET_IMAGE, 1) : 0;
    Combine_SetNativeImageUnderlay(inset ? GUEST_PTR(inset, void *) : 0, WIDGET_ROCK_WINDOW_X, WIDGET_ROCK_WINDOW_Y);
#else
    (void)on;
#endif
}

extern BatchRec g_textBatches[];
extern struct CacheResourceBlockView g_frontendClipBounds;
extern s32 Widget_ComputeWidgetBounds(struct CacheResourceBlockView *, struct CacheResourceBlockView *, WidgetLayout *widget, sm_dldc *);
/* Flushes the queued text sprite batches: when any are queued it selects render mode 0x53333 if
   not already active, saves the clip rectangle and applies the queue's own, then walks the texture
   pages from the lowest first page to the highest last page among the batches, loading each page
   once through Node_GetBankTileTexture and Combine_BindImageTexture (stopping the page when it cannot load) and drawing
   every batch's run of sprites on that page at depth 10 through Rect_DrawRect; finally it restores
   the clip rectangle and empties the queue. */














extern void *Node_GetBankTileTexture(u8 page, s32 a, s32 b);

extern void Combine_BindImageTexture(void *texture);

static inline void Widget_RestoreClipBounds(struct CacheResourceBlockView *clip) {
    N64Eng_SetClipBounds(clip->first, clip->third, clip->second, clip->fourth);
}

extern s32 Node_ClampRectToClip(struct CacheResourceBlockView *rect, struct CacheResourceBlockView *clip);


static inline s32 Widget_OverlapsTextBatchForClear(struct CacheResourceBlockView *area) {
    BatchRec *batch;
    s32 i;

    for (i = 0; i < g_textBatchCount; i++) {
        batch = &g_textBatches[i];
        if (area->second < batch->area.first || batch->area.second < area->first || area->fourth < batch->area.third ||
            batch->area.fourth < area->third) {
            continue;
        }
        return 1;
    }
    return 0;
}

#include "FRONTEND/PAKMENU.H"
#include "ui/n64c_prompt.h"
#include "ui/n64c_steel_caps.h"

/* True for the idle panel of a quarter whose player has no device plugged in: the panel that asks the player to press a
   button to load, which is that seat's current panel while it is idle. Nothing in it is drawn, so an empty quarter shows
   no prompt. The decision is the edition's and not the host's: the panel's images are requested
   from the resource cache when it draws, so a build that drew it would hold other cache entries and other frame heap
   usage than one that did not (the lockstep gate, poll 5061 of pp-1p-match). The quarter shows its prompt again when a
   device returns. */
static s32 pakIdlePanelOfUnpluggedSeat(const void *widget) {
    const struct PakMenuController *page = GUEST_GET(g_pakProfileScreenState, const struct PakMenuController *);
    N64cSteelCap cap;
    s32 seat;

    if (page == 0 || widget == 0) {
        return 0;
    }
    for (seat = 0; seat < 4; seat++) {
        if (page->players[seat].state == 0 && GUEST_GET(page->players[seat].menuWidget, const void *) == widget &&
            !n64c_input_player_prompt_cap(seat, N64C_PROMPT_CONFIRM, &cap, NULL)) {
            return 1;
        }
    }
    return 0;
}
/* A widget's links in the tree, the first three words of every widget. */
#if __SIZEOF_POINTER__ > 4
typedef struct WidgetTreeLinks {
    N64cGuestPtr parent;
    N64cGuestPtr next;
    N64cGuestPtr child;
    s16 id;
    u16 type;
} WidgetTreeLinks;
#else
typedef struct WidgetTreeLinks {
    const struct WidgetTreeLinks *parent;
    const struct WidgetTreeLinks *next;
    const struct WidgetTreeLinks *child;
    s16 id;
    u16 type;
} WidgetTreeLinks;
#endif

/* The player whose Controller Pak quarter holds the widget, or -1 for a widget outside the page. The page keeps each
   quarter's root widget in its players[].sprite. */
static s32 pakSeatOfWidget(const void *widget) {
    const struct PakMenuController *page = GUEST_GET(g_pakProfileScreenState, const struct PakMenuController *);
    const WidgetTreeLinks *node;
    s32 seat;

    if (page == 0) {
        return -1;
    }
    for (node = widget; node != 0; node = GUEST_GET(node->parent, const WidgetTreeLinks *)) {
        for (seat = 0; seat < 4; seat++) {
            if (GUEST_GET(page->players[seat].sprite, const void *) == (const void *)node) {
                return seat;
            }
        }
    }
    if (n64c_pak_part_is_quarter(choicePakPart)) {
        return (s32)(choicePakPart - N64C_PAK_QUARTER_0);
    }
    return -1;
}

/* The slot of a node among its parent's children, and how many children its parent has. */
static u32 widgetSlot(const WidgetTreeLinks *node, u32 *siblings) {
    const WidgetTreeLinks *parent = GUEST_GET(node->parent, const WidgetTreeLinks *);
    const WidgetTreeLinks *child;
    u32 slot = 0;
    u32 count = 0;

    for (child = GUEST_GET(parent->child, const WidgetTreeLinks *); child != 0;
         child = GUEST_GET(child->next, const WidgetTreeLinks *)) {
        if (child == node) {
            slot = count;
        }
        count++;
    }
    *siblings = count;
    return slot;
}

extern long long n64c_boot_missing(const char *symbol);

/* The part of the Controller Pak page a widget draws (n64c_pak_part.h), or none for a widget outside the page. A quarter's
   widgets are the seat's. The frame's widgets have no resource id, so each is named by its slot among the page's
   children, and a strip of the wood by its slot in the strip group. A page with another shape is another screen. */
static N64cPakPart pakPartOfWidget(const void *widget) {
    const struct PakMenuController *page = GUEST_GET(g_pakProfileScreenState, const struct PakMenuController *);
    const WidgetTreeLinks *node;
    const WidgetTreeLinks *window;
    const WidgetTreeLinks *below = 0;
    const WidgetTreeLinks *group = 0;
    u32 slot;
    u32 stripSlot = 0;
    u32 siblings;
    s32 seat;

    if (page == 0 || widget == 0) {
        return N64C_PAK_NONE;
    }
    if (choicePakPart != N64C_PAK_NONE) {
        return choicePakPart;
    }
    seat = pakSeatOfWidget(widget);
    if (seat >= 0) {
        return n64c_pak_seat_part(seat);
    }
    window = GUEST_GET(page->window, const WidgetTreeLinks *);
    for (node = widget; node != 0 && node != window; node = GUEST_GET(node->parent, const WidgetTreeLinks *)) {
        group = below;
        below = node;
    }
    if (node == 0 || below == 0) {
        return N64C_PAK_NONE;
    }
    slot = widgetSlot(below, &siblings);
    if (siblings != N64C_PAK_PAGE_SLOTS) {
        n64c_boot_missing("Controller Pak page layout");
    }
    if (slot == N64C_PAK_STRIP_SLOT) {
        if (group == 0) {
            return N64C_PAK_NONE;
        }
        stripSlot = widgetSlot(group, &siblings);
        if (siblings != N64C_PAK_STRIP_COUNT) {
            n64c_boot_missing("Controller Pak strip group layout");
        }
    }
    return n64c_pak_page_part(slot, stripSlot);
}

static f32 pakWideSlideExtend(void) {
#if __SIZEOF_POINTER__ > 4
    const void *page = GUEST_GET(g_pakProfileScreenState, const void *);
#else
    const void *page = g_pakProfileScreenState;
#endif
    if (!n64c_enhanced_menus() || page == 0) {
        return 0.0f;
    }
    return n64c_menu_wide_pak_extend_get();
}

static s32 pakSlideMarginPx(f32 extend) {
    const f32 raw = n64c_pak_quarter_slide_margin(extend);
    s32 margin;
    if (raw <= 0.0f) {
        return 0;
    }
    margin = (s32)(raw + 0.999f);
    if (margin > (s32)N64C_PAK_SLIDE_BIAS) {
        margin = (s32)N64C_PAK_SLIDE_BIAS;
    }
    return margin;
}

static void pakSlideXBounds(const void *widget, s32 *minXOut, s32 *maxXOut) {
    const f32 extend = pakWideSlideExtend();
    *minXOut = 0;
    *maxXOut = g_frontendViewportWidth;
    if (extend > 0.0f && widget != 0) {
#if __SIZEOF_POINTER__ > 4
        const struct PakMenuController *page = GUEST_GET(g_pakProfileScreenState, const struct PakMenuController *);
        const void *topCol = page ? GUEST_GET(page->top, const void *) : 0;
        const void *bottomCol = page ? GUEST_GET(page->bottom, const void *) : 0;
#else
        const struct PakMenuController *page = g_pakProfileScreenState;
        const void *topCol = page ? (const void *)page->top : 0;
        const void *bottomCol = page ? (const void *)page->bottom : 0;
#endif
        const N64cPakPart part = pakPartOfWidget(widget);
        const s32 margin = pakSlideMarginPx(extend);
        if (n64c_pak_part_is_left_quarter(part) || widget == topCol) {
            *minXOut = -margin;
        } else if (n64c_pak_part_is_right_quarter(part) || widget == bottomCol) {
            *maxXOut = g_frontendViewportWidth + margin;
        }
    }
}

static void pakSlideWidenClip(const void *widget, struct CacheResourceBlockView *clip) {
    s32 minX;
    s32 maxX;
    pakSlideXBounds(widget, &minX, &maxX);
    if (minX < 0 && clip->first <= 0) {
        clip->first = minX;
    }
    if (maxX > g_frontendViewportWidth && clip->second >= g_frontendViewportWidth - 1) {
        clip->second = maxX - 1;
    }
}

static s32 pakSlideBeginDraw(N64cPakPart part, f32 x0, f32 x1, struct CacheResourceBlockView *savedClip, f32 *biasOut,
                             unsigned *tagOut) {
    const f32 extend = pakWideSlideExtend();
    s32 margin;
    *biasOut = 0.0f;
    *tagOut = (unsigned)part;
    if (extend <= 0.0f) {
        return 0;
    }
    margin = pakSlideMarginPx(extend);
    if (n64c_pak_part_is_left_quarter(part) && x0 < 0.0f) {
        s32 effLeft;
        N64Eng_GetClipBounds(&savedClip->first, &savedClip->third, &savedClip->second, &savedClip->fourth);
        effLeft = savedClip->first == 0 ? -margin : savedClip->first;
        if (effLeft < -(s32)N64C_PAK_SLIDE_BIAS) {
            effLeft = -(s32)N64C_PAK_SLIDE_BIAS;
        }
        N64Eng_SetClipBounds(effLeft + (s32)N64C_PAK_SLIDE_BIAS, savedClip->third,
                             savedClip->second + (s32)N64C_PAK_SLIDE_BIAS, savedClip->fourth);
        *biasOut = N64C_PAK_SLIDE_BIAS;
        *tagOut = (unsigned)part | (unsigned)N64C_PAK_PART_BIASED_FLAG;
        return 1;
    }
    if (n64c_pak_part_is_right_quarter(part) && x1 > (f32)g_frontendViewportWidth) {
        s32 effRight;
        N64Eng_GetClipBounds(&savedClip->first, &savedClip->third, &savedClip->second, &savedClip->fourth);
        effRight = (savedClip->second >= g_frontendViewportWidth - 1 && savedClip->second <= g_frontendViewportWidth)
                       ? g_frontendViewportWidth - 1 + margin
                       : savedClip->second;
        N64Eng_SetClipBounds(savedClip->first, savedClip->third, effRight, savedClip->fourth);
        return 1;
    }
    return 0;
}

#if __SIZEOF_POINTER__ > 4
#include <string.h>
extern int n64c_native_ui_bind_cap_get(const void *widget, N64cSteelCap *cap);
extern int n64c_native_ui_bind_focus_get(const void *widget, int *extend);
extern int n64c_native_ui_bind_bracket_alpha(double seconds);
extern void *ESmem_AllocateFrameHeapHigh(s32 size);
extern s32 Frontend_GetImagePixelType(u8 *);
extern s32 Frontend_HasImageFormatMaskComponent(u8 *);

/* Room for a prompt line once its button word reads as a key word. The longest marked prompt string of the five carts is
 * 24 bytes and a key word is shorter than the button word it replaces, so twice that holds every line. */
enum { PROMPT_LINE_CAPACITY = 48 };

/* The seat (0..3) whose Controller Pak profile name entry panel (state 12) owns `widget` as a direct child, or -1.
   Across all five cartridges (US, US Rev A, EU, EU-X, DE) the state 12 panel places its header, 7 name slots, 7
   underlines and horizontal divider at y <= 34, the gamepad-only LETTERS / NEXT SLOT rows at y in 40..58, and the
   DONE row (image 183, dash, DONE text) at y >= 64. */
enum {
    PAK_NAME_LEGEND_TOP_Y = 40,
    PAK_NAME_DONE_ROW_Y = 64,
    PAK_NAME_A_ICON_W = 13,
    PAK_NAME_KB_DONE_LIFT_Y = 22
};

static s32 pakNameEntryChildSeat(const void *widget) {
    const struct PakMenuController *page = GUEST_GET(g_pakProfileScreenState, const struct PakMenuController *);
    const WidgetTreeLinks *node = (const WidgetTreeLinks *)widget;
    const void *parent;
    s32 seat;

    if (page == 0 || node == 0) {
        return -1;
    }
    parent = GUEST_GET(node->parent, const void *);
    if (parent == 0) {
        return -1;
    }
    for (seat = 0; seat < 4; seat++) {
        if (page->players[seat].state == 12 &&
            GUEST_GET(page->players[seat].menuWidget, const void *) == parent) {
            return seat;
        }
    }
    return -1;
}
#endif
extern void Rect_DrawGradientRectangle(f32 x, f32 y, s32 z, f32 width, f32 height, s32 c0, s32 c1, s32 c2, s32 c3);

static inline s32 Widget_OverlapsTextBatchForDraw(struct CacheResourceBlockView *area) {
    BatchRec *batch;
    s32 i;

    for (i = 0; i < g_textBatchCount; i++) {
        batch = &g_textBatches[i];
        if (area->second < batch->area.first || batch->area.second < area->first || area->fourth < batch->area.third ||
            batch->area.fourth < area->third) {
            continue;
        }
        return 1;
    }
    return 0;
}

s32 XPlus_StringLength(u8 *);

GlyphBuffer *Node_GetGlyphBuffer(s32);

void XPlus_SortArray(char *, s32, s32, s32 (*)(char *, char *));

static inline void textBegin(u8 font, u8 style) {
    N64Eng_GetClipBounds(&g_frontendClipBounds.first, &g_frontendClipBounds.third,
                   &g_frontendClipBounds.second, &g_frontendClipBounds.fourth);
    g_textBatchFontId = (s8)font;
    g_textBatchStyle = (s8)style;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_textGlyphBuffer, Node_GetGlyphBuffer((s8)font));
#else
#line 108
    g_textGlyphBuffer = Node_GetGlyphBuffer((s8)font);
#endif
    g_textGlyphSpacing = Node_GetFontLetterSpacing((s8)font);
    g_textLineHeight = Node_GetFontMetricAtC((s8)font);
    g_textVerticalOffset = Node_GetFontMetricAtA((s8)font);
}

static inline s32 textOverlaps(BatchRec *next) {
    s32 i;
    BatchRec *batch;
    for (i = 0; i < g_textBatchCount; i++) {
        batch = &g_textBatches[i];
        if (next->area.second < batch->area.first || batch->area.second < next->area.first ||
            batch->area.third > next->area.fourth || batch->area.fourth < next->area.third) continue;
        return 1;
    }
    return 0;
}

static inline s32 textClipChanged(struct CacheResourceBlockView *current) {
    if (current->first != g_frontendClipBounds.first) return 1;
    if (current->third != g_textClipTop) return 1;
    if (current->second != g_textClipRight) return 1;
    return current->fourth != g_textClipBottom;
}

void Widget_FlushTextBatches(void) {
    u16 first;
    u16 last;
    u16 page;
    s32 i;
    s32 current;
    s32 loaded;
    void *texture;
    struct CacheResourceBlockView clip;
    BatchRec *batch;
    TextSprite *sprite;

    if (g_textBatchCount == 0) {
        return;
    }
    first = 96;
    last = 0;
    if (g_widgetTextBatchMode != 0x53333 || g_frontendRenderStateInitialized == 0) {
        g_widgetTextBatchMode = 0x53333;
        Combine_ConfigurePrimitiveRenderFlags(0x53333);
        g_frontendRenderStateInitialized = 1;
    }
    N64Eng_GetClipBounds(&clip.first, &clip.third, &clip.second, &clip.fourth);
    N64Eng_SetClipBounds(g_frontendClipBounds.first, g_textClipTop, g_textClipRight, g_textClipBottom);
    for (current = 0; current < g_textBatchCount; current++) {
#if __SIZEOF_POINTER__ > 4
        sprite = GUEST_GET(g_textBatches[current].cursor, TextSprite *);
#else
#line 158
        sprite = g_textBatches[current].cursor;
#endif
#line 159
        page = sprite->glyph;
        if (first < page) {
            page = first;
        }
        first = page;
        page = sprite[g_textBatches[current].count - 1].glyph;
        if (page < last) {
            page = last;
        }
        last = page;
    }
#if __SIZEOF_POINTER__ > 4
    Gfx *fontBatchStart = GUEST_GET(g_displayListCursor, Gfx *);
#else
    Gfx *fontBatchStart = g_displayListCursor;
#endif
    for (current = first; current <= last; current++) {
        loaded = 0;
        for (i = 0; i < g_textBatchCount; i++) {
            batch = &g_textBatches[i];
#if __SIZEOF_POINTER__ > 4
            while (current == GUEST_GET(batch->cursor, struct TextSprite *)->glyph && batch->count > 0) {
#else
#line 174
            while (current == batch->cursor->glyph && batch->count > 0) {
#endif
#line 175
#if __SIZEOF_POINTER__ > 4
                sprite = GUEST_GET(batch->cursor, TextSprite *);
#else
#line 175
                sprite = batch->cursor;
#endif
#line 176
                if (!loaded) {
                    texture = Node_GetBankTileTexture(current & 0xFF, g_textBatchFontId, g_textBatchStyle);
                    if (texture == 0) {
                        i = g_textBatchCount;
                        break;
                    }
                    Combine_BindImageTexture(texture);
                    loaded = 1;
                }
                {
                    struct CacheResourceBlockView slideClip;
                    f32 slideBias;
                    unsigned slideTag;
                    s32 slideActive;
#if __SIZEOF_POINTER__ > 4
                    Gfx *firstCommand = GUEST_GET(g_displayListCursor, Gfx *);
#else
#line 186
                    Gfx *firstCommand = g_displayListCursor;
#endif
                    slideActive = pakSlideBeginDraw((N64cPakPart)textPart[i], sprite->x, sprite->x + sprite->width,
                                                    &slideClip, &slideBias, &slideTag);
                    Rect_DrawRect(sprite->x + slideBias, sprite->y, 10.0f, sprite->width, sprite->height,
                                  sprite->color);
                    if (slideActive) {
                        Widget_RestoreClipBounds(&slideClip);
                    }
#if __SIZEOF_POINTER__ > 4
                    n64c_native_menu_item(firstCommand, GUEST_GET(g_displayListCursor, Gfx *), textOwner[i],
                                       2u + sprite->glyph, slideTag);
#else
#line 190
                    n64c_native_menu_item(firstCommand, g_displayListCursor, textOwner[i], 2u + sprite->glyph, slideTag);
#endif
                }
#if __SIZEOF_POINTER__ > 4
                (void)n64c_guest_postinc(&(batch->cursor), (long)sizeof(TextSprite));
#else
#line 192
                batch->cursor++;
#endif
#line 193
                batch->count--;
            }
        }
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(g_currentTaskFrame)) {
        n64c_native_menu_font_range(GUEST_PTR(GUEST_GET(g_currentTaskFrame, Frame *)->commands, const void *),
                                 fontBatchStart, GUEST_GET(g_displayListCursor, Gfx *));
    }
#else
    if (g_currentTaskFrame) {
        n64c_native_menu_font_range(GUEST_PTR(g_currentTaskFrame->commands, const void *),
                                 fontBatchStart, g_displayListCursor);
    }
#endif
    Widget_RestoreClipBounds(&clip);
    g_textBatchCount = 0;
}

#if __SIZEOF_POINTER__ > 4
/* The prompt pixels use the low bit of RGBA5551 for coverage. */
s32 Widget_PromptCapFormat(void) {
    static s32 format = -2;
    s32 i;
    if (format == -2) {
        format = -1;
        for (i = 0; i < 32 && format < 0; i++) {
            u8 id = (u8)i;
            if (Frontend_GetImagePixelType(&id) == 16 && Frontend_HasImageFormatMaskComponent(&id)) format = i;
        }
    }
    return format;
}

/* The width a steel cap takes when it is drawn h tall: it keeps the aspect of its image. */
static f32 Widget_SteelCapFitWidth(const N64cSteelCap *cap, f32 h) {
    int baseW, baseH;
    n64c_steel_cap_size(cap, &baseW, &baseH);
    return h * (f32)baseW / (f32)baseH;
}

/* Draws a steel cap prompt icon in the menu picture: its pixels are a 16 bit image in frame memory and the quad goes
 * into the display list at this point of the widget walk, like any image widget's. Whatever the menu then draws over
 * the widget, the whoosh included, covers and moves the icon with the rest of the picture. x, y, w and h are the
 * icon's box in menu coordinates; the cap keeps its aspect and is centred in it. The queued text batches stay queued:
 * the box is where the words were left blank, and a flush here would renumber the batch the caller is building. */
static void Widget_DrawSteelCap(f32 x, f32 y, f32 w, f32 h, const N64cSteelCap *cap, u8 alpha, const void *owner) {
    Texture *tex;
    u8 *pixels;
    u8 capPixels[2048 * 2];
    int capW, capH, capStride, texels;
    f32 fitW = Widget_SteelCapFitWidth(cap, h);
    Gfx *firstCommand;
    s32 format = Widget_PromptCapFormat();

    if (format < 0 || w <= 0.0f || h <= 0.0f || alpha == 0) return;
    texels = n64c_steel_cap_rgba16(cap, capPixels, 2048, &capW, &capH, &capStride);
    if (!texels) return;
    pixels = ESmem_AllocateFrameHeapHigh(texels * 2);
    tex = ESmem_AllocateFrameHeapHigh(sizeof(Texture));
    if (!pixels || !tex) return;
    memcpy(pixels, capPixels, (size_t)texels * 2u);
    memset(tex, 0, sizeof(Texture));
    tex->format = (u8)format;
    tex->width = (s16)capW;
    tex->height = (s16)capH;
    tex->stride = (s16)capStride;
    tex->rows = (s16)capH;
    tex->size = texels * 2;
    tex->data = GUEST_WORD(u32, pixels);
    x += (w - fitW) * 0.5f;
    if (g_widgetTextBatchMode != 0x53333 || g_frontendRenderStateInitialized == 0) {
        g_widgetTextBatchMode = 0x53333;
        Combine_ConfigurePrimitiveRenderFlags(0x53333);
        g_frontendRenderStateInitialized = 1;
    }
    Combine_BindImageTexture(tex);
    {
        struct CacheResourceBlockView slideClip;
        f32 slideBias;
        unsigned slideTag;
        s32 slideActive;
        firstCommand = GUEST_GET(g_displayListCursor, Gfx *);
        slideActive = pakSlideBeginDraw(pakPartOfWidget(owner), x, x + fitW, &slideClip, &slideBias, &slideTag);
        Rect_DrawRect(x + slideBias, y, 0.0f, fitW, h, ((u32)alpha << 24) | 0xFFFFFF);
        if (slideActive) {
            Widget_RestoreClipBounds(&slideClip);
        }
        n64c_native_menu_item(firstCommand, GUEST_GET(g_displayListCursor, Gfx *), drawingSelection ? 0 : owner, 1,
                           slideTag);
    }
}

static void Widget_DrawPromptCap(f32 x, f32 y, f32 w, f32 h, s32 glyph, u8 alpha, const void *owner) {
    N64cSteelCap cap;
    n64c_input_menu_prompt_cap(glyph, &cap, NULL);
    Widget_DrawSteelCap(x, y, w, h, &cap, alpha, owner);
}

/* The Player Stats cursor around the focused Game Bindings cell: four gold corner brackets one menu pixel thick, with
 * arms a quarter of the cell's height plus two (the cursor's 6 by 5 arms around its 23 by 20 box), one pixel outside
 * the cell and extend past its right edge (the cell's [X]), pulsing as that cursor does. The cell's own words or steel
 * cap follow. */
enum { BIND_BRACKET_GOLD = 0xFFA800 };
static void Widget_DrawBindFocusBrackets(const struct CacheResourceBlockView *area, const sm_dldc *args, f32 extend,
                                         const void *owner) {
    const f32 sx = args->XScale > 0.0f ? args->XScale : 1.0f, sy = args->YScale > 0.0f ? args->YScale : 1.0f;
    const f32 left = (f32)area->first - sx, top = (f32)area->third - sy;
    const f32 width = (f32)(area->second - area->first + 1) + 2.0f * sx + (extend > 0.0f ? extend : 0.0f);
    const f32 height = (f32)(area->fourth - area->third + 1) + 2.0f * sy;
    f32 armW = (height / sy * 0.25f + 2.0f) * sx, armH = (height / sy * 0.25f + 2.0f) * sy;
    const s32 pulse = n64c_native_ui_bind_bracket_alpha(N64Eng_GetTimeSeconds());
    const u32 alpha = (u32)(pulse * (s32)args->alpha / 255);
    const s32 color = (s32)((alpha << 24) | BIND_BRACKET_GOLD);
    Gfx *firstCommand;
    s32 corner;

    if (alpha == 0 || width <= 2.0f * sx || height <= 2.0f * sy) return;
    if (armW > width * 0.5f) armW = width * 0.5f;
    if (armH > height * 0.5f) armH = height * 0.5f;
    if (g_widgetTextBatchMode != 0x53533 || g_frontendRenderStateInitialized == 0) {
        g_widgetTextBatchMode = 0x53533;
        Combine_ConfigurePrimitiveRenderFlags(0x53533);
        g_frontendRenderStateInitialized = 1;
    }
    Combine_BindImageTexture(0);
    firstCommand = GUEST_GET(g_displayListCursor, Gfx *);
    for (corner = 0; corner < 4; corner++) {
        const f32 x = (corner & 1) ? left + width - armW : left;
        const f32 y = (corner & 2) ? top + height - sy : top;
        const f32 stemX = (corner & 1) ? left + width - sx : left;
        const f32 stemY = (corner & 2) ? top + height - armH : top;
        Rect_DrawGradientRectangle(x, y, 0, armW, sy, color, color, color, color);
        Rect_DrawGradientRectangle(stemX, stemY, 0, sx, armH, color, color, color, color);
    }
    n64c_native_menu_item(firstCommand, GUEST_GET(g_displayListCursor, Gfx *), drawingSelection ? 0 : owner, 1,
                       pakPartOfWidget(owner));
}

/* Writes the prompt line `text` into `line` with its button word [word_from, word_to) replaced by the language's word
 * for a key, and moves the cap span [*capFrom, *capTo) with the text after the word. Returns the new length, or 0 for a
 * word outside the line or a line longer than the buffer, which is a stop. */
static s32 Widget_NamePromptKey(const u8 *text, s32 length, const N64cPromptMark *mark, u8 *line, s32 *capFrom,
                                s32 *capTo) {
    const s32 key = (s32)strlen(mark->key_word);
    const s32 named = length - (mark->word_to - mark->word_from) + key;
    if (mark->word_from < 0 || mark->word_to > length || mark->word_to <= mark->word_from ||
        named > PROMPT_LINE_CAPACITY) {
        n64c_boot_missing("prompt word outside its line");
        return 0;
    }
    memcpy(line, text, (size_t)mark->word_from);
    memcpy(line + mark->word_from, mark->key_word, (size_t)key);
    memcpy(line + mark->word_from + key, text + mark->word_to, (size_t)(length - mark->word_to));
    if (*capFrom >= mark->word_to) {
        *capFrom += named - length;
        *capTo += named - length;
    }
    return named;
}

/* The glyph of the prompt a text widget of the Controller Pak idle panel subtree names without its own button word
 * (such as "PRESS THE 'A' "), or -1 when none does. Bounded depth guards against malformed trees. */
static s32 pakIdlePanelSplitGlyph(const WidgetTreeLinks *node, s32 depth) {
    N64cPromptMark prevMark;
    for (; node != 0; node = GUEST_GET(node->next, const WidgetTreeLinks *)) {
        if (node->type == 4) {
            const TextWidget *tw = (const TextWidget *)node;
            if (tw->stringId != -1 && n64c_frontend_mark(tw->stringId, &prevMark) && prevMark.glyph >= 0 &&
                prevMark.word_to == prevMark.word_from) {
                return prevMark.glyph;
            }
        }
        if (depth > 0 && GUEST_GET(node->child, const WidgetTreeLinks *) != 0) {
            const s32 glyph = pakIdlePanelSplitGlyph(GUEST_GET(node->child, const WidgetTreeLinks *), depth - 1);
            if (glyph >= 0) {
                return glyph;
            }
        }
    }
    return -1;
}

/* The cap a Controller Pak quarter's prompt shows. While the keyboard drives the menu (player 1's device is the keyboard)
   every quarter names the key that confirms, ENTER, as the tabs beside the page name theirs. Otherwise a quarter shows the
   cap of the device that plays its own port. */
static int pakPromptCap(s32 seat, int glyph, N64cSteelCap *cap, N64cPromptNoun *noun) {
    if (seat > 0 && n64c_input_player_family(0) == N64C_INPUT_FAMILY_KBM &&
        n64c_input_player_prompt_cap(0, glyph, cap, noun)) {
        return 1;
    }
    return n64c_input_player_prompt_cap(seat, glyph, cap, noun);
}

/* The Controller Pak idle prompt splits "PRESS THE 'A' " and "BUTTON TO" across separate text widgets inside the idle
 * panel. The line that holds the button word carries a prompt word mark (`mark`, N64C_MARK_PROMPT_WORD). When the panel
 * names the prompt's input on another line and the seat's device reads that input as a key, the word is renamed for a
 * key ("KEY TO"). */
static s32 pakIdleSplitKeyWord(const TextWidget *widget, const u8 *text, s32 length, const N64cPromptMark *mark,
                               u8 *line) {
    const struct PakMenuController *page = GUEST_GET(g_pakProfileScreenState, const struct PakMenuController *);
    const WidgetTreeLinks *node;
    const WidgetTreeLinks *panel;
    N64cSteelCap cap;
    N64cPromptNoun noun = N64C_PROMPT_NOUN_BUTTON;
    s32 seat;
    s32 glyph;
    s32 inIdle = 0;

    if (page == 0 || widget == 0 || mark->glyph != N64C_MARK_PROMPT_WORD || !mark->key_word) {
        return 0;
    }
    seat = pakSeatOfWidget(widget);
    if (seat < 0 || page->players[seat].state != 0) {
        return 0;
    }
    panel = GUEST_GET(page->players[seat].menuWidget, const WidgetTreeLinks *);
    if (panel == 0) {
        return 0;
    }
    for (node = (const WidgetTreeLinks *)widget; node != 0; node = GUEST_GET(node->parent, const WidgetTreeLinks *)) {
        if (node == panel) {
            inIdle = 1;
            break;
        }
    }
    if (!inIdle) {
        return 0;
    }
    glyph = pakIdlePanelSplitGlyph(GUEST_GET(panel->child, const WidgetTreeLinks *), 8);
    if (glyph < 0 || !pakPromptCap(seat, glyph, &cap, &noun) || noun != N64C_PROMPT_NOUN_KEY) {
        return 0;
    }
    {
        s32 noCapFrom = 0, noCapTo = 0;
        return Widget_NamePromptKey(text, length, mark, line, &noCapFrom, &noCapTo);
    }
}

/* Extra trailing gap after an inline prompt cap when proceeding text follows it. */
static f32 Widget_InlineCapTrailGap(const N64cSteelCap *cap, f32 xScale) {
    int baseW, baseH;
    n64c_steel_cap_size(cap, &baseW, &baseH);
    return (f32)n64c_steel_cap_trail_gap_for_width(baseW, g_textGlyphSpacing) * xScale;
}

/* The width of one line of text whose prompt words [capFrom, capTo) are a steel cap `capW` wide instead. The cap is one
 * glyph of the line: the glyph spacing sits between it and the words on either side, plus `trailGap` before any
 * proceeding text after the cap, and the words it replaces take no room. The line is measured, centred and walked with
 * this width, so the cap sits at the prompt's place in the line. */
static f32 Widget_MeasureLineWithCap(s32 font, u8 *text, s32 length, s32 capFrom, s32 capTo, f32 capW,
                                     f32 trailGap, f32 xScale) {
    const f32 spacing = g_textGlyphSpacing * xScale;
    f32 width = capW;
    if (capFrom > 0) width += Node_MeasureTextPrefix(font, text, capFrom) * xScale + spacing;
    if (capTo < length) width += Node_MeasureTextPrefix(font, text + capTo, length - capTo) * xScale + spacing + trailGap;
    return width;
}
#endif

void Widget_DrawImageWidget(WidgetFrontendDrawImageWidget *widget, sm_dldc args) {
    struct CacheResourceBlockView box;
    struct CacheResourceBlockView area;
    struct CacheResourceBlockView saved;
    struct CacheResourceBlockView clip;
    s32 clipped;
    s32 texture;
    s32 color;

    clipped = 0;
    if (Widget_ComputeWidgetBounds(&area, &box, widget, &args) == 0) {
        return;
    }
    if (widget->flags & 0x200) {
        N64Eng_GetClipBounds(&saved.first, &saved.third, &saved.second, &saved.fourth);
        clip = saved;
        pakSlideWidenClip(widget, &clip);
        if (Node_ClampRectToClip(&clip, &box) == 0) {
            return;
        }
        clipped = 1;
        N64Eng_SetClipBounds(clip.first, clip.third, clip.second, clip.fourth);
    }
    if (Widget_OverlapsTextBatchForClear(&area)) {
        Widget_FlushTextBatches();
    }
    /* Keep the authentic ROM yellow triangles (100 and 101) inside SKINS and OPTIONS medallions. */
#if __SIZEOF_POINTER__ > 4
    if (widget->image == N64C_MENU_FRAME_IMAGE_LEFT) {
        s32 barTex = Node_GetImageTexture(N64C_MENU_IMAGE_MEDALLION_BAR, 1);
        if (barTex) Combine_RegisterMedallionBarTexture(GUEST_PTR(barTex, void *));
    }
    /* The N64 A glyph on the Controller Pak profile name entry DONE row (state 12): a keyboard seat always confirms
       with Enter (drawn left-aligned at its cap width), while a controller seat draws its confirm button cap. */
    if (widget->image == N64C_MENU_IMAGE_PAK_NAME_A) {
        N64cSteelCap cap;
        const s32 seat = pakSeatOfWidget(widget);
        const s32 keyboard = seat >= 0 && n64c_input_player_family(seat) == N64C_INPUT_FAMILY_KBM;
        const f32 boxH = (f32)(area.fourth - area.third + 1);
        f32 boxW = (f32)(area.second - area.first + 1);
        s32 ok = 1;
        if (keyboard) {
            n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM, &cap);
            boxW = Widget_SteelCapFitWidth(&cap, boxH);
        } else if (seat >= 0) {
            ok = n64c_input_player_prompt_cap(seat, N64C_PROMPT_CONFIRM, &cap, NULL);
        } else {
            n64c_input_menu_prompt_cap(N64C_PROMPT_CONFIRM, &cap, NULL);
        }
        if (ok) {
            Widget_DrawSteelCap((f32)area.first, (f32)area.third, boxW, boxH, &cap, (u8)args.alpha, widget);
        }
        if (clipped) N64Eng_SetClipBounds(saved.first, saved.third, saved.second, saved.fourth);
        return;
    }
#endif
    /* The rock's inset is baked into the rock (widgetBakeRockInset), so the page's own inset widget draws nothing: the
       wallpaper is one image, with no second rectangle to place, clip or seam. */
    if (!drawingSelection && widget->image == N64C_NATIVE_MENU_ART_INSET_IMAGE) {
        if (clipped) N64Eng_SetClipBounds(saved.first, saved.third, saved.second, saved.fourth);
        return;
    }
    texture = Node_GetImageTexture(widget->image, 1);
#if __SIZEOF_POINTER__ > 4
    {
        s32 drawAlpha = args.alpha;
        /* Keep colored weapon loadout icons (152..179) vivid under Enhanced Menus instead of fading to silhouettes. */
        if (n64c_enhanced_menus() && drawAlpha == 100 && widget->image >= 152 && widget->image <= 179) {
            drawAlpha = 220;
        }
        color = (drawAlpha << 24) | 0xFFFFFF;
    }
#else
    color = (args.alpha << 24) | 0xFFFFFF;
#endif
    if (g_widgetTextBatchMode != 0x53333 || g_frontendRenderStateInitialized == 0) {
        g_widgetTextBatchMode = 0x53333;
        Combine_ConfigurePrimitiveRenderFlags(0x53333);
        g_frontendRenderStateInitialized = 1;
    }
    if (!drawingSelection && widget->image != N64C_NATIVE_MENU_ART_ROCK_IMAGE &&
        (area.second - area.first + 1) >= 280 && (area.fourth - area.third + 1) >= 180 &&
        n64c_menu_title_rock_backdrop()) {
        s32 rockTexture = Node_GetImageTexture(N64C_NATIVE_MENU_ART_ROCK_IMAGE, 1);
        if (rockTexture) {
            Gfx *rockCommand;
            /* The rock with its inset baked in is one backdrop: the span tells the native list to place it through one
               aspect cover of the menu rows 18 to 201. It is written before the rock's first command is taken, so the
               art record that replaces the rock's commands does not cover it. */
            NATIVE_SPAN(N64C_MARK_BACKDROP_BEGIN, 18u | 201u << 12);
#if __SIZEOF_POINTER__ > 4
            rockCommand = GUEST_GET(g_displayListCursor, Gfx *);
#else
            rockCommand = g_displayListCursor;
#endif
            Combine_BindImageTexture(GUEST_PTR(rockTexture, void *));
            widgetBakeRockInset(1);
            Rect_DrawRect(0.0f, 18.0f, 0.0f, 284.0f, 183.0f, 0xFFFFFFFFu);
            widgetBakeRockInset(0);
#if __SIZEOF_POINTER__ > 4
            n64c_native_menu_art(rockCommand, GUEST_GET(g_displayListCursor, Gfx *), N64C_NATIVE_MENU_ART_ROCK_IMAGE, 18, 201, 0,
                              284, (int)(u8)args.alpha);
#else
            n64c_native_menu_art(rockCommand, g_displayListCursor, N64C_NATIVE_MENU_ART_ROCK_IMAGE, 18, 201, 0, 284,
                              (int)(u8)args.alpha);
#endif
            NATIVE_SPAN(N64C_MARK_BACKDROP_END, 0);
            texture = Node_GetImageTexture(widget->image, 1);
        }
    }
    {
        struct CacheResourceBlockView slideClip;
        f32 slideBias;
        unsigned slideTag;
        s32 slideActive;
#if __SIZEOF_POINTER__ > 4
        Gfx *artFirstCommand = GUEST_GET(g_displayListCursor, Gfx *);
        Gfx *firstCommand;
#else
        Gfx *artFirstCommand = g_displayListCursor;
        Gfx *firstCommand;
#endif
        Combine_BindImageTexture(GUEST_PTR(texture, void *));
#if __SIZEOF_POINTER__ > 4
        firstCommand = GUEST_GET(g_displayListCursor, Gfx *);
#else
#line 235
        firstCommand = g_displayListCursor;
#endif
        slideActive = pakSlideBeginDraw(pakPartOfWidget(widget), (f32)area.first, (f32)(area.second + 1), &slideClip,
                                        &slideBias, &slideTag);
        widgetBakeRockInset(!drawingSelection && widget->image == N64C_NATIVE_MENU_ART_ROCK_IMAGE);
        widgetFadeFrameEdges(drawingSelection ? 0 : widget->image);
        Rect_DrawRect((f32)area.first + slideBias, area.third, 0.0f, area.second - area.first + 1,
                      area.fourth - area.third + 1, color);
        widgetBakeRockInset(0);
        widgetFadeFrameEdges(0);
        if (slideActive) {
            Widget_RestoreClipBounds(&slideClip);
        }
#if __SIZEOF_POINTER__ > 4
        n64c_native_menu_item(firstCommand, GUEST_GET(g_displayListCursor, Gfx *), drawingSelection ? 0 : widget, 0,
                           slideTag);
        n64c_native_menu_art(artFirstCommand, GUEST_GET(g_displayListCursor, Gfx *), widget->image, area.third,
                          area.fourth + 1, area.first, area.second + 1, (int)(u8)args.alpha);
#else
#line 239
        n64c_native_menu_item(firstCommand, g_displayListCursor, drawingSelection ? 0 : widget, 0, slideTag);
        n64c_native_menu_art(artFirstCommand, g_displayListCursor, widget->image, area.third, area.fourth + 1, area.first,
                          area.second + 1, (int)(u8)args.alpha);
#endif
    }
    if (widget->image == N64C_MENU_FRAME_IMAGE_LEFT)
        n64c_native_menu_frame_edge(0, area.first > 0 ? area.first : 0, (int)(u8)args.alpha);
    else if (widget->image == N64C_MENU_FRAME_IMAGE_RIGHT_WIDE || widget->image == N64C_MENU_FRAME_IMAGE_RIGHT_NARROW)
        n64c_native_menu_frame_edge(1, area.second + 1 < 282 ? area.second + 1 : 282, (int)(u8)args.alpha);
    if (clipped) {
        N64Eng_SetClipBounds(saved.first, saved.third, saved.second, saved.fourth);
    }
}

void Widget_DrawGradientWidget(WidgetLayout *widget, sm_dldc args) {
    struct CacheResourceBlockView box;
    struct CacheResourceBlockView area;
    struct CacheResourceBlockView saved;
    struct CacheResourceBlockView clip;
    s32 clipped;
    struct CacheResourceBlockView panelArea;
    s32 pauseBackdrop;
    s32 fullBottomBar;

    clipped = 0;
    if (Widget_ComputeWidgetBounds(&area, &box, widget, &args) == 0) {
        return;
    }
    if (((u8)(widget->colors[0] >> 24) | (u8)(widget->colors[1] >> 24) | (u8)(widget->colors[2] >> 24) |
         (u8)(widget->colors[3] >> 24)) == 0) {
        return;
    }
    panelArea = area;
    pauseBackdrop = !drawingSelection && (widget->flags & WIDGET_FLAG_FULL_TARGET) && n64c_enhanced_menus();
    fullBottomBar = !drawingSelection && !pauseBackdrop && n64c_enhanced_menus() && g_frontendViewportHeight > 0 &&
                    area.fourth == g_frontendViewportHeight - 1 &&
                    widget->colors[0] == 0xFF000000u && widget->colors[1] == 0xFF000000u &&
                    widget->colors[2] == 0xFF000000u && widget->colors[3] == 0xFF000000u;
    /* The opaque black bars along the frame's top and bottom edges hid the world above and below the cartridge's
       4:3 rock art in native VI overscan. On any Enhanced Menus rock-backdrop page (Arena Select, Character Select,
       Weapon Loadout, Pause Tabbed Options, etc.) the zoomed rock already fills the whole viewport, so these opaque
       black bars would cut stark black strips across the rock backdrop: skip them. */
    if (!drawingSelection && !pauseBackdrop && n64c_enhanced_menus() && g_frontendViewportHeight > 0 &&
        widget->colors[0] == 0xFF000000u && widget->colors[1] == 0xFF000000u &&
        widget->colors[2] == 0xFF000000u && widget->colors[3] == 0xFF000000u &&
        (area.third <= 0 || area.fourth >= g_frontendViewportHeight - 1) &&
        (n64c_menu_solid_backdrop() || n64c_menu_rock_backdrop())) {
        return;
    }
    if (pauseBackdrop) {
        area.first = 0;
        area.third = 0;
        area.second = g_frontendViewportWidth;
        area.fourth = g_frontendViewportHeight;
    } else if (fullBottomBar) {
        area.fourth = g_frontendViewportHeight;
        box.fourth = g_frontendViewportHeight;
    }
    if (fullBottomBar || (!pauseBackdrop && (widget->flags & 0x200))) {
        N64Eng_GetClipBounds(&saved.first, &saved.third, &saved.second, &saved.fourth);
        clip = saved;
        if (fullBottomBar && clip.fourth < g_frontendViewportHeight) {
            clip.fourth = g_frontendViewportHeight;
        }
        pakSlideWidenClip(widget, &clip);
        if (!pauseBackdrop && (widget->flags & 0x200) && Node_ClampRectToClip(&clip, &box) == 0) {
            return;
        }
        clipped = 1;
        N64Eng_SetClipBounds(clip.first, clip.third, clip.second, clip.fourth);
    }
    if (Widget_OverlapsTextBatchForDraw(&area)) {
        Widget_FlushTextBatches();
    }
    if (g_widgetTextBatchMode != 0x53533 || g_frontendRenderStateInitialized == 0) {
        g_widgetTextBatchMode = 0x53533;
        Combine_ConfigurePrimitiveRenderFlags(0x53533);
        g_frontendRenderStateInitialized = 1;
    }
    Combine_BindImageTexture(0);
    {
        struct CacheResourceBlockView slideClip;
        f32 slideBias;
        unsigned slideTag;
        s32 slideActive;
#if __SIZEOF_POINTER__ > 4
        Gfx *firstCommand = GUEST_GET(g_displayListCursor, Gfx *);
#else
#line 280
        Gfx *firstCommand = g_displayListCursor;
#endif
        slideActive = pakSlideBeginDraw(pakPartOfWidget(widget), (f32)area.first, (f32)(area.second + 1), &slideClip,
                                        &slideBias, &slideTag);
        Rect_DrawGradientRectangle((f32)area.first + slideBias, area.third, 0.0f, area.second - area.first + 1,
                                   area.fourth - area.third + 1,
                                   (widget->colors[0] & 0xFFFFFF) | ((args.alpha * (u8)(widget->colors[0] >> 24) / 255) << 24),
                                   (widget->colors[1] & 0xFFFFFF) | ((args.alpha * (u8)(widget->colors[1] >> 24) / 255) << 24),
                                   (widget->colors[2] & 0xFFFFFF) | ((args.alpha * (u8)(widget->colors[2] >> 24) / 255) << 24),
                                   (widget->colors[3] & 0xFFFFFF) | ((args.alpha * (u8)(widget->colors[3] >> 24) / 255) << 24));
        if (slideActive) {
            Widget_RestoreClipBounds(&slideClip);
        }
        if (pauseBackdrop) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(g_currentTaskFrame)) {
                n64c_native_full_wide_range(GUEST_PTR(GUEST_GET(g_currentTaskFrame, Frame *)->commands, const void *),
                                         firstCommand, GUEST_GET(g_displayListCursor, Gfx *));
            }
#else
            if (g_currentTaskFrame) {
                n64c_native_full_wide_range(GUEST_PTR(g_currentTaskFrame->commands, const void *),
                                         firstCommand, g_displayListCursor);
            }
#endif
        }
#if __SIZEOF_POINTER__ > 4
        n64c_native_menu_item(firstCommand, GUEST_GET(g_displayListCursor, Gfx *), drawingSelection ? 0 : widget, 1,
                           slideTag);
#else
#line 288
        n64c_native_menu_item(firstCommand, g_displayListCursor, drawingSelection ? 0 : widget, 1, slideTag);
#endif
    }
    if (pauseBackdrop && panelArea.second > panelArea.first && panelArea.fourth > panelArea.third &&
        (panelArea.first > 0 || panelArea.third > 0 || panelArea.second < g_frontendViewportWidth ||
         panelArea.fourth < g_frontendViewportHeight)) {
        /* Subtle dynamic vertical vertex gradient shadow behind the pause menu panel (zoomed with menu items). */
        enum { PAUSE_PANEL_BACKING_TOP_ALPHA = 0x72, PAUSE_PANEL_BACKING_BOTTOM_ALPHA = 0x94 };
        const u32 backingTop = ((u32)(args.alpha * PAUSE_PANEL_BACKING_TOP_ALPHA / 255) << 24);
        const u32 backingBottom = ((u32)(args.alpha * PAUSE_PANEL_BACKING_BOTTOM_ALPHA / 255) << 24);
#if __SIZEOF_POINTER__ > 4
        Gfx *backingCommand = GUEST_GET(g_displayListCursor, Gfx *);
#else
        Gfx *backingCommand = g_displayListCursor;
#endif
        Rect_DrawGradientRectangle(panelArea.first, panelArea.third, 0.0f,
                                   panelArea.second - panelArea.first + 1,
                                   panelArea.fourth - panelArea.third + 1,
                                   backingTop, backingTop, backingBottom, backingBottom);
#if __SIZEOF_POINTER__ > 4
        n64c_native_menu_item(backingCommand, GUEST_GET(g_displayListCursor, Gfx *), widget, 1,
                           pakPartOfWidget(widget));
#else
        n64c_native_menu_item(backingCommand, g_displayListCursor, widget, 1, 0);
#endif
    }
    if (clipped) {
        N64Eng_SetClipBounds(saved.first, saved.third, saved.second, saved.fourth);
    }
}

void Widget_DrawTextWidget(TextWidget *widget, sm_dldc args) {
    struct CacheResourceBlockView box, saved, clip, area, current;
    s32 clipped, length, width, mismatch, count, i, tempX, tempY;
    u8 font, style;
    u8 *text;
    f32 x, y, sub; u8 *resolved;
    BatchRec *batch;
    TextSprite *sprites, *sprite;
    sm_font_char *glyph;
    u32 color; s16 glyphId;
    N64cPromptMark mark;
    s32 slideMinX;
    s32 slideMaxX;
#if __SIZEOF_POINTER__ > 4
    s32 capFrom = 0, capTo = 0, capSeat = -1;
    N64cPromptGlyph capGlyph = N64C_PROMPT_CONFIRM;
    N64cPromptNoun capNoun = N64C_PROMPT_NOUN_BUTTON;
    f32 capX = 0.0f, capW = 0.0f, capTrailGap = 0.0f;
    N64cSteelCap promptCap;
    u8 promptLine[PROMPT_LINE_CAPACITY];
#endif
#if __SIZEOF_POINTER__ > 4
    resolved = GUEST_GET(widget->text, u8 *);
#else
#line 305
    resolved = widget->text;
#endif
#line 306
    clipped = 0;
    if (!resolved) {
        if (widget->stringId == -1) return;
        resolved = (u8 *)Node_GetStringByIndex(widget->stringId);
    }
    text=resolved;
    if (!Widget_ComputeWidgetBounds(&area, &box, widget, &args)) return;
    if (widget->flags & NODE_FLAG_SLIDER_TEXT) {
        /* The percent text sits inside the slider's bar: at the font's full height it touched both borders, so its
           glyphs are drawn smaller. The bar's box is already laid out, so the centring below keeps the text in the
           middle of the bar. */
        args.XScale *= WIDGET_SLIDER_TEXT_SCALE;
        args.YScale *= WIDGET_SLIDER_TEXT_SCALE;
    }
#if __SIZEOF_POINTER__ > 4
    /* The focused Game Bindings cell wears the Player Stats brackets, outside any clip of its own. */
    {
        int extend = 0;
        if (n64c_native_ui_bind_focus_get(widget, &extend))
            Widget_DrawBindFocusBrackets(&area, &args, (f32)extend * args.XScale, widget);
    }
#endif
    if (widget->flags & 0x200) {
        N64Eng_GetClipBounds(&saved.first, &saved.third, &saved.second, &saved.fourth);
        clip = saved;
        pakSlideWidenClip(widget, &clip);
        if (!Node_ClampRectToClip(&clip, &box)) return;
        clipped = 1;
        N64Eng_SetClipBounds(clip.first, clip.third, clip.second, clip.fourth);
    }
#if __SIZEOF_POINTER__ > 4
    /* A Game Bindings cell with a steel cap draws the cap in place of its words. */
    {
        N64cSteelCap bound;
        if (n64c_native_ui_bind_cap_get(widget, &bound)) {
            const f32 cellW = (f32)(area.second - area.first + 1), cellH = (f32)(area.fourth - area.third + 1);
            int capW, capH;
            f32 drawW, drawH;
            f32 capX = (f32)area.first;
            n64c_steel_cap_size(&bound, &capW, &capH);
            drawW = (f32)capW * args.XScale;
            drawH = (f32)capH * args.YScale;
            if ((widget->align & 3) == 1) capX += (cellW - drawW) * 0.5f;
            else if ((widget->align & 3) == 2) capX += cellW - drawW;
            Widget_DrawSteelCap(capX, (f32)area.third + (cellH - drawH) * 0.5f, drawW, drawH, &bound,
                                (u8)args.alpha, widget);
            if (clipped) N64Eng_SetClipBounds(saved.first, saved.third, saved.second, saved.fourth);
            return;
        }
    }
#endif
    length = XPlus_StringLength(text);
    /* The port marks the text where it comes from (n64c_prompt_marks.h), by the widget's string id. A connector is a
       "=" that joined the words to a glyph the menu draws as a cap, and is left out. A prompt is the words that name an
       input: they are left blank and a steel cap is drawn. A span that does not lie in the text is a stop. */
    if (widget->stringId != -1 && n64c_frontend_mark(widget->stringId, &mark)) {
        if (mark.to > length || (mark.glyph == N64C_MARK_CONNECTOR && mark.from != 0 && mark.to != length)) {
            n64c_boot_missing("prompt mark outside its string");
        } else if (mark.glyph == N64C_MARK_CONNECTOR) {
            if (mark.from == 0) {
                text += mark.to;
                length -= mark.to;
            } else {
                length = mark.from;
            }
        }
#if __SIZEOF_POINTER__ > 4
        else if (mark.glyph == N64C_MARK_PROMPT_WORD) {
            /* The button word of a prompt another line names: a key's word on the Controller Pak idle panel. */
            const s32 named = pakIdleSplitKeyWord(widget, text, length, &mark, promptLine);
            if (named > 0) {
                text = promptLine;
                length = named;
            }
        } else {
            capFrom = mark.from;
            capTo = mark.to;
            capGlyph = (N64cPromptGlyph)mark.glyph;
            /* On the Controller Pak page the prompt is that quarter's player's, on that player's device (a quarter with
               no device draws no idle panel at all, Widget_DrawWidget). */
            capSeat = pakSeatOfWidget(widget);
            if (capSeat < 0) {
                n64c_input_menu_prompt_cap(capGlyph, &promptCap, &capNoun);
            } else if (!pakPromptCap(capSeat, capGlyph, &promptCap, &capNoun)) {
                capFrom = 0;
                capTo = 0;
            }
            /* A key is called a key: "PRESS THE ENTER KEY", where a pad keeps "PRESS THE A BUTTON". */
            if (capTo > capFrom && capNoun == N64C_PROMPT_NOUN_KEY && mark.key_word) {
                const s32 named = Widget_NamePromptKey(text, length, &mark, promptLine, &capFrom, &capTo);
                if (named > 0) {
                    text = promptLine;
                    length = named;
                }
            }
        }
#endif
    }
    if (args.flags & 0x100) { font=widget->fontSelected; style=widget->styleSelected; }
    else if (args.flags & 0x40) { font=widget->fontAlt; style=widget->styleAlt; }
    else { font=widget->font; style=widget->style; }
    if ((s8)font == -1) font=widget->font;
    if ((s8)style == -1) style=widget->style;
    if (args.flags & 0x100) {
        font = widget->font; style = widget->style;
    }
    if (g_textBatchCount) {
        N64Eng_GetClipBounds(&current.first, &current.third, &current.second, &current.fourth);
        mismatch = textClipChanged(&current);
        if (mismatch || g_textBatchFontId != (s8)font || g_textBatchStyle != (s8)style) {
            if (g_textBatchCount) Widget_FlushTextBatches();
            textBegin(font, style);
        }
    } else textBegin(font, style);
    {
        const f32 originalWidth = Node_MeasureTextPrefix((s8)font, text, length) * args.XScale;
        f32 textWidth = originalWidth;
#if __SIZEOF_POINTER__ > 4
        if (capTo > capFrom) {
            capW = Widget_SteelCapFitWidth(&promptCap, g_textLineHeight * args.YScale);
            capTrailGap = capTo < length ? Widget_InlineCapTrailGap(&promptCap, args.XScale) : 0.0f;
            textWidth = Widget_MeasureLineWithCap((s8)font, text, length, capFrom, capTo, capW, capTrailGap,
                                                  args.XScale);
        }
#endif
        width = (s32)textWidth;
        {
            N64cPixelBox measured;
            measured.first = (int)area.first;
            measured.second = (int)area.second;
            measured.third = (int)area.third;
            measured.fourth = (int)area.fourth;
            x = (f32)n64c_text_left(&measured, width, (N64cAlign)(widget->align & 3));
#if __SIZEOF_POINTER__ > 4
            /* The archive also lays out prompts by placing the first glyph of each line.
             * Keep the original run's midpoint when a cap changes that line's length. */
            if (capTo > capFrom && (widget->align & 3) == N64C_ALIGN_LEFT) {
                x += (originalWidth - textWidth) * 0.5f;
            }
#endif
        }
        y = 0.0f;
        switch (widget->align & 12) {
            case 0: y = (f32)area.third - g_textVerticalOffset * args.YScale; break;
            case 4:
                y = (f32)(area.third + area.fourth) * 0.5f - g_textVerticalOffset * args.YScale -
                    ((f32)g_textLineHeight * 0.5f) * args.YScale;
                break;
            case 8:
                sub = (g_textLineHeight + g_textVerticalOffset) * args.YScale;
                y = (f32)area.fourth - sub;
                break;
        }
        y = (f32)n64c_text_snap_pixel(y);
    }
#line 358
    batch=&g_textBatches[g_textBatchCount];
    tempX=x; batch->area.first=tempX; batch->area.second=tempX+width;
    tempY=(s32)y+(s32)(g_textVerticalOffset*args.YScale);
    batch->area.third=tempY; batch->area.fourth=tempY+(s32)(g_textLineHeight*args.YScale);
    if (batch->area.first >= batch->area.second) batch->area.second=batch->area.first+1;
    if (batch->area.fourth <= batch->area.third) batch->area.fourth=batch->area.third+1;
    if (textOverlaps(batch)) { Widget_FlushTextBatches(); textBegin(font, style); }
    sprite=ESmem_AllocateFrameHeapHigh(length*sizeof(TextSprite));
    sprites=sprite;
    textOwner[g_textBatchCount] = drawingSelection ? 0 : widget;
    textPart[g_textBatchCount] = pakPartOfWidget(widget);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_textBatches[g_textBatchCount].cursor, sprites);
#else
#line 370
    g_textBatches[g_textBatchCount].cursor=sprites;
#endif
    {
        u32 alpha = args.alpha;
        u32 rgb = 0xFFFFFFu;
        if (widget->flags & NODE_FLAG_SLIDER_TEXT) {
            /* Slider percent text: the font glyph carries a black outline that the tint does not reach, so a dark
             * tint drew the body as the same black as the outline and the digits merged into blocks. A light body
             * keeps the outline as the edge over both the lit fill and the dark trough, in the row's own state. */
            rgb = 0xFFF2D0u;
        } else if (args.flags & 0x100) {
            if (n64c_menu_pause_root()) {
                alpha = (alpha * 160u) / 255u;
            }
            rgb = 0xE8DABCu;
        }
        color = (alpha << 24) | rgb;
    }
#line 372
    count=0;
    pakSlideXBounds(widget, &slideMinX, &slideMaxX);

    for (i=0; i<length; i++) {
        glyphId=*text-32;
        sprite->glyph=glyphId;
#if __SIZEOF_POINTER__ > 4
        glyph=&GUEST_GET(g_textGlyphBuffer, struct GlyphBuffer *)->glyphs[glyphId];
#else
#line 377
        glyph=&g_textGlyphBuffer->glyphs[glyphId];
#endif
        sprite->color=color;
        sprite->x=x;
        sprite->y=y+glyph->BaselineOffset*args.YScale;
        sprite->width=glyph->width*args.XScale;
        sprite->height=glyph->height*args.YScale;
        text++;
#if __SIZEOF_POINTER__ > 4
        if (i == capFrom && capTo > capFrom) {
            capX = x;
            x += capW + g_textGlyphSpacing*args.XScale + capTrailGap;
        }
        if (i >= capFrom && i < capTo) {
            if (sprite->x < (f32)slideMaxX && sprite->x + sprite->width > (f32)slideMinX) {
                Node_GetBankTileTexture(glyphId & 0xFF, g_textBatchFontId, g_textBatchStyle);
            }
            continue; /* the cap took the room of these words */
        }
#endif
        if (sprite->x < (f32)slideMaxX && sprite->x + sprite->width > (f32)slideMinX) { sprite++; count++; }
        x+=glyph->width*args.XScale; x+=g_textGlyphSpacing*args.XScale;
    }
#if __SIZEOF_POINTER__ > 4
    if (capTo > capFrom) {
        Widget_DrawSteelCap(capX, (f32)tempY, capW, g_textLineHeight*args.YScale, &promptCap, (u8)args.alpha, widget);
    }
#endif
    if (clipped) N64Eng_SetClipBounds(saved.first, saved.third, saved.second, saved.fourth);
    if (count>0) {
        g_textBatches[g_textBatchCount].count=count;
#if __SIZEOF_POINTER__ > 4
        XPlus_SortArray(GUEST_GET(g_textBatches[g_textBatchCount].cursor, char *), count, sizeof(TextSprite), Node_CompareRecordShortValuesRomEntry);
#else
#line 390
        XPlus_SortArray((char *)g_textBatches[g_textBatchCount].cursor, count, sizeof(TextSprite), Node_CompareRecordShortValuesRomEntry);
#endif
#line 391
        g_textBatchCount++;
        if (g_textBatchCount>=16) Widget_FlushTextBatches();
    }
}

#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WIDGETRECAT1A.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ > 4
typedef struct DraftWidget {
    N64cGuestPtr parent;
    N64cGuestPtr next;
    N64cGuestPtr child;
    s16 id;
    u16 type;
    u16 reservedHalfword;
    u16 flags;
    s16 x;
    s16 y;
    s16 width;
    s16 height;
    char pad1C[0x10];
    N64cGuestPtr normal;
    N64cGuestPtr selected;
    N64cGuestPtr disabled;
} DraftWidget;
#else
#line 400
typedef struct DraftWidget {
    struct DraftWidget *parent;
    struct DraftWidget *next;
    struct DraftWidget *child;
    s16 id;
    u16 type;
    u16 reservedHalfword;
    u16 flags;
    s16 x;
    s16 y;
    s16 width;
    s16 height;
    char pad1C[0x10];
    struct DraftWidget *normal;
    struct DraftWidget *selected;
    struct DraftWidget *disabled;
} DraftWidget;
#endif

#include "COMMON/WIDGETRECAT1A.H"
extern void Widget_DrawVisibleSiblings(void *, DrawArgsFrontendDrawVisibleWidgetClipped);
extern s32 Menu_GetElementHandlerFlags(s32);

void Widget_DrawWidget(DraftWidget *, sm_dldc);
static inline void drawWidgetChoice(DraftWidget *widget, sm_dldc args) {
        struct CacheResourceBlockView area;
        struct CacheResourceBlockView box;
        DraftWidget *child;
        if (Widget_ComputeWidgetBounds(&area, &box, widget, &args)) {
#if __SIZEOF_POINTER__ > 4
            if (args.flags & 0x100) child = GUEST_GET(widget->disabled, struct DraftWidget *);
#else
#line 427
            if (args.flags & 0x100) child = widget->disabled;
#endif
#if __SIZEOF_POINTER__ > 4
            else if (args.flags & 0x40) child = GUEST_GET(widget->selected, struct DraftWidget *);
#else
#line 428
            else if (args.flags & 0x40) child = widget->selected;
#endif
#if __SIZEOF_POINTER__ > 4
            else child = GUEST_GET(widget->normal, struct DraftWidget *);
#else
#line 429
            else child = widget->normal;
#endif
            if (child) {
                args.x -= (s32)(child->x * args.XScale);
                args.y -= (s32)(child->y * args.YScale);
                int wasSelection = drawingSelection;
                const N64cPakPart savedPakPart = choicePakPart;
                if (choicePakPart == N64C_PAK_NONE) {
                    choicePakPart = pakPartOfWidget(widget);
                }
#if __SIZEOF_POINTER__ > 4
                drawingSelection |= child == GUEST_GET(widget->selected, DraftWidget *) && (args.flags & 0x40) && !(args.flags & 0x100);
#else
                drawingSelection |= child == widget->selected && (args.flags & 0x40) && !(args.flags & 0x100);
#endif
                /* The choice that has the selection says where it is: its top left in menu pixels (trace evidence). */
                if (drawingSelection && !wasSelection)
                    n64c_native_menu_cursor(area.first, area.third);
                Widget_DrawWidget(child, args);
                choicePakPart = savedPakPart;
                drawingSelection = wasSelection;
            }
        }
}

static inline void drawWidgetResetGroup(DraftWidget *widget, sm_dldc args) {
        struct CacheResourceBlockView box;
        struct CacheResourceBlockView saved;
        struct CacheResourceBlockView clip;
        struct CacheResourceBlockView area;
        s32 clipped;
        clipped = 0;
        g_frontendRenderStateInitialized = 0;
        if (Widget_ComputeWidgetBounds(&area, &box, widget, &args)) {
            if (widget->flags & 0x200) {
                N64Eng_GetClipBounds(&saved.first, &saved.third, &saved.second, &saved.fourth);
                clip = saved;
                pakSlideWidenClip(widget, &clip);
                if (!Node_ClampRectToClip(&clip, &box)) return;
                clipped = 1;
                N64Eng_SetClipBounds(clip.first, clip.third, clip.second, clip.fourth);
            }
#if __SIZEOF_POINTER__ > 4
            Widget_DrawVisibleSiblings(GUEST_GET(widget->child, struct DraftWidget *), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#else
#line 461
            Widget_DrawVisibleSiblings(widget->child, VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#endif
            if (clipped) N64Eng_SetClipBounds(saved.first, saved.third, saved.second, saved.fourth);
        }
}

/* The soft drop shadow of an Enhanced Menus floating box (WIDGET_FLAG_PANEL_SHADOW), drawn on the backdrop around the
   rectangle the box shows before the box sets its own clip, so its children's clip never cuts it. The box shows its
   draw rectangle cut to the clip box of a group that clips (box, or 0 for none): the open and close fade draws the
   panel scaled about its centre while the clip box keeps its unscaled rows, and a shadow around the scaled rectangle
   would leave bright gaps and detached cap bands above and below the box. It follows the draw's alpha and scale, and
   no cell of it lies inside the box (ui/n64c_panel_shadow.h). */
static void drawPanelShadow(DraftWidget *widget, const struct CacheResourceBlockView *area,
                            const struct CacheResourceBlockView *box, const sm_dldc *args) {
    N64cPanelShadowCell cells[N64C_PANEL_SHADOW_CELLS];
    struct CacheResourceBlockView reach;
    const N64cPanelShadowCell *cell;
    f32 left = (f32)area->first;
    f32 top = (f32)area->third;
    f32 right = (f32)(area->second + 1);
    f32 bottom = (f32)(area->fourth + 1);
    s32 count;
    s32 i;
    Gfx *firstCommand;

    if (box != 0 && !n64c_panel_shadow_shown(&left, &top, &right, &bottom, (f32)box->first, (f32)box->third,
                                             (f32)box->second, (f32)box->fourth)) {
        return;
    }
    count = n64c_panel_shadow_cells(left, top, right, bottom, args->XScale, args->YScale, args->alpha, cells,
                                    N64C_PANEL_SHADOW_CELLS);
    if (count == 0) {
        return;
    }
    reach.first = (s32)cells[0].x;
    reach.third = (s32)cells[0].y;
    reach.second = (s32)(cells[count - 1].x + cells[count - 1].w);
    reach.fourth = (s32)(cells[count - 1].y + cells[count - 1].h);
    for (i = 0; i < count; i++) {
        if ((s32)cells[i].x < reach.first) reach.first = (s32)cells[i].x;
        if ((s32)(cells[i].x + cells[i].w) > reach.second) reach.second = (s32)(cells[i].x + cells[i].w);
    }
    if (Widget_OverlapsTextBatchForDraw(&reach)) {
        Widget_FlushTextBatches();
    }
    if (g_widgetTextBatchMode != 0x53533 || g_frontendRenderStateInitialized == 0) {
        g_widgetTextBatchMode = 0x53533;
        Combine_ConfigurePrimitiveRenderFlags(0x53533);
        g_frontendRenderStateInitialized = 1;
    }
    Combine_BindImageTexture(0);
#if __SIZEOF_POINTER__ > 4
    firstCommand = GUEST_GET(g_displayListCursor, Gfx *);
#else
    firstCommand = g_displayListCursor;
#endif
    for (i = 0; i < count; i++) {
        cell = &cells[i];
        Rect_DrawGradientRectangle(cell->x, cell->y, 0.0f, cell->w, cell->h, (s32)(cell->alpha[0] << 24),
                                   (s32)(cell->alpha[1] << 24), (s32)(cell->alpha[2] << 24),
                                   (s32)(cell->alpha[3] << 24));
    }
#if __SIZEOF_POINTER__ > 4
    n64c_native_menu_item(firstCommand, GUEST_GET(g_displayListCursor, Gfx *), widget, 1, pakPartOfWidget(widget));
#else
    n64c_native_menu_item(firstCommand, g_displayListCursor, widget, 1, pakPartOfWidget(widget));
#endif
}

/* The lit frame of an Enhanced Menus floating box, laid over its stripes and gradient after its children are drawn: the
   amber glow under the top edge, the deepening toward the bottom and sides and the two rims (ui/n64c_panel_frame.h).
   The box shows its draw rectangle cut to the clip box of a group that clips, as the drop shadow does. */
static void drawPanelFrame(DraftWidget *widget, const struct CacheResourceBlockView *area,
                           const struct CacheResourceBlockView *box, const sm_dldc *args) {
    N64cPanelFrameCell cells[N64C_PANEL_FRAME_CELLS];
    f32 left = (f32)area->first;
    f32 top = (f32)area->third;
    f32 right = (f32)(area->second + 1);
    f32 bottom = (f32)(area->fourth + 1);
    s32 count;
    s32 i;
    Gfx *firstCommand;

    if (box != 0 && !n64c_panel_shadow_shown(&left, &top, &right, &bottom, (f32)box->first, (f32)box->third,
                                             (f32)box->second, (f32)box->fourth)) {
        return;
    }
    count = n64c_panel_frame_cells(left, top, right, bottom, args->XScale, args->YScale, args->alpha, cells,
                                   N64C_PANEL_FRAME_CELLS);
    if (count == 0) {
        return;
    }
    /* The text batches are not flushed first: the words the children queued draw after these cells, so they stay on top. */
    if (g_widgetTextBatchMode != 0x53533 || g_frontendRenderStateInitialized == 0) {
        g_widgetTextBatchMode = 0x53533;
        Combine_ConfigurePrimitiveRenderFlags(0x53533);
        g_frontendRenderStateInitialized = 1;
    }
    Combine_BindImageTexture(0);
#if __SIZEOF_POINTER__ > 4
    firstCommand = GUEST_GET(g_displayListCursor, Gfx *);
#else
    firstCommand = g_displayListCursor;
#endif
    for (i = 0; i < count; i++) {
        Rect_DrawGradientRectangle(cells[i].x, cells[i].y, 0.0f, cells[i].w, cells[i].h, (s32)cells[i].argb[0],
                                   (s32)cells[i].argb[1], (s32)cells[i].argb[2], (s32)cells[i].argb[3]);
    }
#if __SIZEOF_POINTER__ > 4
    n64c_native_menu_item(firstCommand, GUEST_GET(g_displayListCursor, Gfx *), widget, 1, pakPartOfWidget(widget));
#else
    n64c_native_menu_item(firstCommand, g_displayListCursor, widget, 1, pakPartOfWidget(widget));
#endif
}

static inline void drawWidgetGroup(DraftWidget *widget, sm_dldc args) {
        struct CacheResourceBlockView box;
        struct CacheResourceBlockView area;
        struct CacheResourceBlockView saved;
        struct CacheResourceBlockView clip;
        s32 clipped;
        clipped = 0;
        if (Widget_ComputeWidgetBounds(&area, &box, widget, &args)) {
            if ((widget->flags & WIDGET_FLAG_PANEL_SHADOW) && !drawingSelection && n64c_enhanced_menus()) {
                drawPanelShadow(widget, &area, (widget->flags & 0x200) ? &box : 0, &args);
            }
            if (widget->flags & 0x200) {
                N64Eng_GetClipBounds(&saved.first, &saved.third, &saved.second, &saved.fourth);
                clip = saved;
                pakSlideWidenClip(widget, &clip);
                if (!Node_ClampRectToClip(&clip, &box)) return;
                clipped = 1;
                N64Eng_SetClipBounds(clip.first, clip.third, clip.second, clip.fourth);
            }
#if __SIZEOF_POINTER__ > 4
            Widget_DrawVisibleSiblings(GUEST_GET(widget->child, struct DraftWidget *), VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#else
#line 481
            Widget_DrawVisibleSiblings(widget->child, VALUE_BITS(DrawArgsFrontendDrawVisibleWidgetClipped, args));
#endif
            if ((widget->flags & WIDGET_FLAG_PANEL_SHADOW) && !drawingSelection && n64c_enhanced_menus()) {
                drawPanelFrame(widget, &area, (widget->flags & 0x200) ? &box : 0, &args);
            }
            if (clipped) N64Eng_SetClipBounds(saved.first, saved.third, saved.second, saved.fourth);
        }
}

extern s32 Menu_PointerDrawPoint(float *x, float *y);
extern void Menu_PointerDrawHit(Element *element, float across, float left, float width);

static void pointer_draw_widget(DraftWidget *widget, sm_dldc args)
{
    float x, y, across;
    Element *element = (Element *)widget;
    if (!Menu_PointerDrawPoint(&x, &y) || (element->flags & 0x100)) return;

    struct CacheResourceBlockView draw, hit;
    if (!Widget_ComputeWidgetBounds(&draw, &hit, (WidgetLayout *)widget, &args) || (args.flags & 0x100))
        return;
    s32 left, top, right, bottom;
    N64Eng_GetClipBounds(&left, &top, &right, &bottom);
    N64cMenuRect bounds = {draw.first, draw.third, draw.second - draw.first + 1, draw.fourth - draw.third + 1};
    N64cMenuRect clip = {left, top, right - left, bottom - top};
    float winW, winH;
    const int surfW = (int)g_frontendViewportWidth, surfH = (int)g_frontendViewportHeight;
    if (surfW > 0 && surfH > 0 && n64c_menu_pak_window_get(&winW, &winH)) {
        /* The nine rect page: the widget sits where the page's map drew it, so the click lands on what is on the screen. */
        float placed[4] = {bounds.x, bounds.y, bounds.x + bounds.width, bounds.y + bounds.height};
        if (!n64c_menu_layout_pak_place(winW, winH, (float)surfW, (float)surfH, placed)) return;
        const float toX = (float)surfW / winW, toY = (float)surfH / winH;
        bounds = (N64cMenuRect){placed[0] * toX, placed[1] * toY, (placed[2] - placed[0]) * toX,
                                (placed[3] - placed[1]) * toY};
        clip = (N64cMenuRect){0.0f, 0.0f, (float)surfW, (float)surfH};
        if (n64c_menu_pointer_hit(x, y, bounds, clip, &across))
            Menu_PointerDrawHit(element, across, bounds.x, bounds.width);
        return;
    }
    const float pakExtend = n64c_menu_pointer_pak_extend_get();
    if (pakExtend > 0.0f) {
        const N64cPakPart pakPart = pakPartOfWidget(widget);
        float dx = 0.0f, dy = 0.0f;
        if (n64c_pak_part_shift(pakPart, pakExtend, &dx, &dy)) {
            bounds.x += dx;
            bounds.y += dy;
            if (left <= 0 && right >= g_frontendViewportWidth) {
                clip.x = -pakExtend;
                clip.width = (float)g_frontendViewportWidth + 2.0f * pakExtend;
            } else {
                const float cLeft = (n64c_pak_part_is_left_quarter(pakPart) && left <= 0) ? -pakExtend : (float)left + dx;
                const float cRight = (n64c_pak_part_is_right_quarter(pakPart) && right >= g_frontendViewportWidth)
                                         ? (float)g_frontendViewportWidth + pakExtend
                                         : (float)right + dx;
                clip.x = cLeft;
                clip.width = cRight > cLeft ? cRight - cLeft : 0.0f;
            }
            if (top > 0 || bottom < g_frontendViewportHeight) {
                clip.y += dy;
            } else {
                clip.y = 0.0f;
                clip.height = (float)g_frontendViewportHeight;
            }
        }
    }
    if (n64c_menu_pointer_hit(x, y, bounds, clip, &across))
        Menu_PointerDrawHit(element, across, bounds.x, bounds.width);
}

void Widget_DrawWidget(DraftWidget *widget, sm_dldc args) {
    pointer_draw_widget(widget, args);
    if (pakIdlePanelOfUnpluggedSeat(widget)) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    {
        const s32 nameSeat = pakNameEntryChildSeat(widget);
        if (nameSeat >= 0 && n64c_input_player_family(nameSeat) == N64C_INPUT_FAMILY_KBM) {
            if (widget->y >= PAK_NAME_LEGEND_TOP_Y && widget->y < PAK_NAME_DONE_ROW_Y) {
                return;
            }
            if (widget->y >= PAK_NAME_DONE_ROW_Y) {
                args.y -= (s32)(PAK_NAME_KB_DONE_LIFT_Y * args.YScale);
                if (widget->type != 3) {
                    N64cSteelCap enterCap;
                    int capW, capH;
                    n64c_steel_cap_for_prompt(N64C_INPUT_FAMILY_KBM, N64C_PROMPT_CONFIRM, &enterCap);
                    n64c_steel_cap_size(&enterCap, &capW, &capH);
                    if (capW > PAK_NAME_A_ICON_W) {
                        args.x += (s32)((f32)(capW - PAK_NAME_A_ICON_W) * args.XScale);
                    }
                }
            }
        }
    }
#endif
    switch (widget->type) {
    case 3:
        Widget_DrawImageWidget((void *)widget, args);
        break;
    case 4:
        Widget_DrawTextWidget((void *)widget, args);
        break;
    case 6:
        Widget_DrawGradientWidget((void *)widget, args);
        break;
    case 8:
        drawWidgetChoice(widget, args);
        break;
    case 2:
        drawWidgetResetGroup(widget, args);
        break;
    case 1:
        drawWidgetGroup(widget, args);
        break;
    default: {
        s32 flags;
        flags = Menu_GetElementHandlerFlags(widget->type);
        if (!(flags & 1)) {
            N64Eng_ResetRenderState();
            g_frontendRenderStateInitialized = 0;
        }
        if (Smos_InvokeWidgetCallback((void *)widget, args) && !(flags & 1)) {
            N64Eng_RenderNoop();
            g_frontendRenderStateInitialized = 0;
        }
        break;
    }
    }
}

/* Applies a widget's flags, opacity and scale to the draw context, computes its draw rectangle
   (scaled about its centre when any scale is not 1) and its hit box, and clips the hit box to the
   screen. Returns 1 when the widget is visible, and then moves the context origin and clip to the
   draw rectangle. */
s32 Widget_ComputeWidgetBounds(struct CacheResourceBlockView *draw, struct CacheResourceBlockView *hit, WidgetLayout *widget, sm_dldc *ctx) {
    u16 flags = widget->flags;
    s32 parentFlags = ctx->flags;
    f32 parentScaleX = ctx->XScale;
    f32 parentScaleY = ctx->YScale;
    s32 centred = flags & 0x800;
    s32 useDraw = flags & 0x400;
    s32 halfW = widget->width >> 1;
    s32 halfH = widget->height >> 1;
    s32 drawHalfW;
    s32 drawHalfH;
    s32 centreX;
    s32 centreY;

    if (!(parentFlags & 0x4000)) {
        ctx->flags = parentFlags | (flags & 0x140);
    }
    ctx->flags |= widget->flags & 0x609;
    if (widget->alpha < 0xFF) {
        ctx->alpha = ctx->alpha * widget->alpha / 255;
    }
    if (ctx->flags & 1) {
        ctx->alpha >>= 1;
    }
    if (ctx->alpha == 0) {
        return 0;
    }
    if (!(widget->flags & 8)) {
        return 0;
    }
    if (ctx->XScale != 1.0f || ctx->YScale != 1.0f || widget->scaleX != 1.0f || widget->scaleY != 1.0f) {
        centreX = (widget->x + widget->offsetX + widget->width * 0.5f) * ctx->XScale;
        centreY = (widget->y + widget->offsetY + widget->height * 0.5f) * ctx->YScale;
        ctx->XScale *= widget->scaleX;
        ctx->YScale *= widget->scaleY;
        drawHalfW = widget->width * ctx->XScale * 0.5f;
        drawHalfH = widget->height * ctx->YScale * 0.5f;
        draw->first = centreX - drawHalfW + ctx->x;
        draw->second = centreX + drawHalfW + ctx->x;
        draw->third = centreY - drawHalfH + ctx->y;
        draw->fourth = centreY + drawHalfH + ctx->y;
    } else {
        draw->first = ctx->x + widget->x + widget->offsetX;
        draw->third = ctx->y + widget->y + widget->offsetY;
        draw->second = draw->first + widget->width - 1;
        draw->fourth = draw->third + widget->height - 1;
        drawHalfW = widget->width >> 1;
        drawHalfH = widget->height >> 1;
    }
    centreX = (f32)(widget->x + widget->width / 2) * parentScaleX;
    centreY = (f32)(widget->y + widget->height / 2) * parentScaleY;
    if (centred && useDraw) {
        *hit = *draw;
    } else if (!centred && !useDraw) {
        if (parentScaleX != 1.0f) {
            hit->first = (s32)(widget->x * parentScaleX) + ctx->x;
        } else {
            hit->first = widget->x + ctx->x;
        }
        hit->second = hit->first + widget->width;
        if (parentScaleY != 1.0f) {
            hit->third = (s32)(widget->y * parentScaleY) + ctx->y;
        } else {
            hit->third = widget->y + ctx->y;
        }
        hit->fourth = hit->third + widget->height;
    } else if (centred) {
        hit->first = centreX - drawHalfW + ctx->x;
        hit->third = centreY - drawHalfH + ctx->y;
        hit->second = centreX + drawHalfW + ctx->x;
        hit->fourth = centreY + drawHalfH + ctx->y;
    } else {
        hit->first = centreX - halfW + widget->offsetX + ctx->x;
        hit->third = centreY - halfH + widget->offsetY + ctx->y;
        hit->second = centreX + halfW + widget->offsetX + ctx->x;
        hit->fourth = centreY + halfH + widget->offsetY + ctx->y;
    }
    {
        s32 minX;
        s32 maxX;
        pakSlideXBounds(widget, &minX, &maxX);
        if (hit->first < minX) {
            hit->first = minX;
        } else if (hit->first > maxX) {
            return 0;
        }
        if (hit->second < minX) {
            return 0;
        }
        if (hit->second > maxX) {
            hit->second = maxX;
        }
    }
    if (hit->third < 0) {
        hit->third = 0;
    } else if (hit->third > g_frontendViewportHeight) {
        return 0;
    }
    if (hit->fourth < 0) {
        return 0;
    }
    if (hit->fourth > g_frontendViewportHeight) {
        hit->fourth = g_frontendViewportHeight;
    }
    if (hit->second <= hit->first) {
        hit->second = hit->first + 1;
    }
    if (hit->fourth <= hit->third) {
        hit->fourth = hit->third + 1;
    }
    ctx->x = draw->first;
    ctx->y = draw->third;
    ctx->Rgn = *draw;
    return 1;
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_WIDGET_WIDGET_DRAWTEXTWIDGET_C.H")
#include "../../../include/PORT/GUEST_CHECKS/SRC_FRONTEND_WIDGET_WIDGET_DRAWTEXTWIDGET_C.H"
#endif
#endif
/* end of guest layout checks */
