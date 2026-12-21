#ifndef PORT_NATIVE_SPAN_H
#define PORT_NATIVE_SPAN_H
/* The placement spans the game submits to the native renderer (render/native_queue.h): a HUD element's anchor, a view
   border, a split screen panel with its span, a menu zoom section with its factor. Each goes to the native submission
   queue at the place of the display list cursor, and nothing is written into the list. They are submitted only while a
   reader wants them (the native menu switch or the native shadow, n64c_native_spans_wanted).

   Including files need Gfx and g_displayListCursor, as HUD_ANCHOR.H does. */
#if __SIZEOF_POINTER__ > 4
#include <stdint.h>
#include "gfx/n64c_dl_tags.h"
#include "render/native_item_place.h"
#include "render/native_queue.h"

extern _Bool n64c_native_spans_wanted(void);

/* The host address of the next command slot of the list being built: where a native submission belongs. */
#define NATIVE_LIST_CURSOR() ((const void *)GUEST_GET(g_displayListCursor, Gfx *))

/* A macro and not a function so it reads the includer's own g_displayListCursor where it is used. */
#define Native_SpanTag(kind_, data_)                                                                                  \
    do {                                                                                                              \
        if (n64c_native_spans_wanted()) {                                                                             \
            n64c_native_queue_span(NATIVE_LIST_CURSOR(), (kind_), (data_));                                           \
        }                                                                                                             \
    } while (0)

/* A pixel position as the quarter pixels (12 bits) a panel tag holds. */
static inline unsigned Native_SpanQuarter(float pixels) {
    float quarters = pixels * 4.0f;

    if (quarters < 0.0f) {
        quarters = 0.0f;
    }
    if (quarters > 4095.0f) {
        quarters = 4095.0f;
    }
    return (unsigned)(quarters + 0.5f);
}

/* A zoom factor as the 16.16 fixed point a zoom tag holds. */
static inline unsigned Native_SpanFixed(float factor) {
    return factor > 0.0f ? (unsigned)(factor * 65536.0f + 0.5f) : 0u;
}

/* A colour fill the renderer draws natively at this place in the list (n64c_native_queue_fill), for a fill the game would
   write as a set fill colour and a fill rectangle. n64c_native_fill_wanted says whether the edges fit the native screen
   and the native menu switch is on. The edges are the ones the guest's fill rectangle takes. */
extern _Bool n64c_native_fill_wanted(int left, int top, int right, int bottom);
#define NATIVE_FILL_RECT(r_, g_, b_, a_, left_, top_, right_, bottom_)                                                \
    n64c_native_queue_fill(NATIVE_LIST_CURSOR(), (r_), (g_), (b_), (a_), (left_), (top_), (right_), (bottom_))
extern _Bool n64c_native_ui_part(const char *name);
/* A fill the game writes with an alpha of 0 (a view's edge mask in a blended pass): it changes no pixel, so with the native
   menu switch on it is not written at all. guest_ is the fill's own statement. */
#define NATIVE_FILL_INVISIBLE(guest_)                                                                                 \
    do {                                                                                                              \
        if (!n64c_native_ui_part("fill")) {                                                                           \
            guest_;                                                                                                   \
        }                                                                                                             \
    } while (0)
/* An opaque black fill rectangle the guest writes in fill cycle (its right and bottom edge included): a native fill that
   ends one past them, or guest_, the fill's own statement, when the native fill is not wanted. */
#define NATIVE_FILL_BLACK_INCLUSIVE(x0_, y0_, x1_, y1_, guest_)                                                       \
    do {                                                                                                              \
        int nativeL_ = (int)(x0_), nativeT_ = (int)(y0_), nativeR_ = (int)(x1_) + 1, nativeB_ = (int)(y1_) + 1;       \
        if (n64c_native_fill_wanted(nativeL_, nativeT_, nativeR_, nativeB_)) {                                        \
            NATIVE_FILL_RECT(0, 0, 0, 255, nativeL_, nativeT_, nativeR_, nativeB_);                                   \
        } else {                                                                                                      \
            guest_;                                                                                                   \
        }                                                                                                             \
    } while (0)
/* The 8 bit channel a 5551 colour word holds for an 8 bit channel value: the top 5 bits, widened by repeating them. */
#define NATIVE_RGB5_TO_8(v_) ((((v_) >> 3) << 3) | (((v_) >> 3) >> 2))

#define NATIVE_SPAN(kind, data) Native_SpanTag((kind), (data))
#define NATIVE_SPAN_HUD_BEGIN(anchor, in_panel)                                                                       \
    Native_SpanTag((anchor) == 1 ? ((in_panel) ? N64C_MARK_HUD_PANEL_LEFT_BEGIN : N64C_MARK_HUD_LEFT_BEGIN)          \
                   : (anchor) == 2 ? ((in_panel) ? N64C_MARK_HUD_PANEL_RIGHT_BEGIN : N64C_MARK_HUD_RIGHT_BEGIN)      \
                   : (anchor) == 3 ? N64C_MARK_HUD_TOP_BEGIN                                                         \
                   : (anchor) == 4 ? N64C_MARK_HUD_BOTTOM_BEGIN                                                      \
                                   : N64C_MARK_HUD_END,                                                              \
                   0)
#define NATIVE_SPAN_BORDER_BEGIN(side)                                                                                \
    Native_SpanTag((side) == 1 ? N64C_MARK_BORDER_LEFT_BEGIN                                                         \
                   : (side) == 2 ? N64C_MARK_BORDER_RIGHT_BEGIN                                                      \
                   : (side) == 3 ? N64C_MARK_BORDER_TOP_BEGIN                                                        \
                                 : N64C_MARK_BORDER_BOTTOM_BEGIN,                                                    \
                   0)
#define NATIVE_SPAN_PANEL_BEGIN(left, right) \
    Native_SpanTag(N64C_MARK_PANEL_BEGIN_BASE, Native_SpanQuarter(left) | Native_SpanQuarter(right) << 12)
#else
#define NATIVE_SPAN(kind, data) ((void)0)
#define NATIVE_SPAN_HUD_BEGIN(anchor, in_panel) ((void)0)
#define NATIVE_SPAN_BORDER_BEGIN(side) ((void)0)
#define NATIVE_SPAN_PANEL_BEGIN(left, right) ((void)0)
#endif
#endif
