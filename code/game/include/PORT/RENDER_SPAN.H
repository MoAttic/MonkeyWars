#ifndef PORT_RENDER_SPAN_H
#define PORT_RENDER_SPAN_H
/* Placement updates affect subsequent native items on the current frame. */
#include <stdint.h>
#include "renderer/r_texrect.h"
#include "renderer/r_item_place.h"
#include "renderer/r_queue.h"

#define R_LIST_CURSOR() ((const void *)GUEST_GET(g_displayListCursor, void *))

#define R_SpanTag(kind_, data_) R_QueueSpan(R_LIST_CURSOR(), (kind_), (data_))

/* A pixel position as the quarter pixels (12 bits) a panel tag holds. */
static inline unsigned R_SpanQuarter(float pixels) {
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
static inline unsigned R_SpanFixed(float factor) {
    return factor > 0.0f ? (unsigned)(factor * 65536.0f + 0.5f) : 0u;
}

#define R_FILL_RECT(r_, g_, b_, a_, left_, top_, right_, bottom_)                                                \
    R_QueueFill(R_LIST_CURSOR(), (r_), (g_), (b_), (a_), (left_), (top_), (right_), (bottom_))
extern _Bool UI_ImagesPart(const char *name);
/* The 8 bit channel a 5551 colour word holds for an 8 bit channel value: the top 5 bits, widened by repeating them. */
#define R_RGB5_TO_8(v_) ((((v_) >> 3) << 3) | (((v_) >> 3) >> 2))

#define R_SPAN(kind, data) R_SpanTag((kind), (data))
#define R_SPAN_HUD_BEGIN(anchor, in_panel)                                                                       \
    R_SpanTag((anchor) == 1 ? ((in_panel) ? R_MARK_HUD_PANEL_LEFT_BEGIN : R_MARK_HUD_LEFT_BEGIN)          \
                   : (anchor) == 2 ? ((in_panel) ? R_MARK_HUD_PANEL_RIGHT_BEGIN : R_MARK_HUD_RIGHT_BEGIN)      \
                   : (anchor) == 3 ? R_MARK_HUD_TOP_BEGIN                                                         \
                   : (anchor) == 4 ? R_MARK_HUD_BOTTOM_BEGIN                                                      \
                                   : R_MARK_HUD_END,                                                              \
                   0)
#define R_SPAN_BORDER_BEGIN(side)                                                                                \
    R_SpanTag((side) == 1 ? R_MARK_BORDER_LEFT_BEGIN                                                         \
                   : (side) == 2 ? R_MARK_BORDER_RIGHT_BEGIN                                                      \
                   : (side) == 3 ? R_MARK_BORDER_TOP_BEGIN                                                        \
                                 : R_MARK_BORDER_BOTTOM_BEGIN,                                                    \
                   0)
#define R_SPAN_PANEL_BEGIN(left, right) \
    R_SpanTag(R_MARK_PANEL_BEGIN_BASE, R_SpanQuarter(left) | R_SpanQuarter(right) << 12)
#endif
