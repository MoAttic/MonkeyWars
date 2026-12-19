#ifndef PORT_HUD_ANCHOR_H
#define PORT_HUD_ANCHOR_H
/* A HUD element declares the view edge it is placed from, and a view border rectangle declares its side, around the
   display list it writes (shim/n64c_hud.h). The widescreen renderer then moves the element into the pillar beside that
   edge. It reads nothing from where or how wide a draw is.

   The anchor is the base the element's own code measures from: an x that starts at view->x is HUD_ANCHOR_LEFT, an x
   that starts at view->x + view->width is HUD_ANCHOR_RIGHT, and a centred or projected element declares nothing.

   Including files need Frame, TimingWorld,
   g_currentTaskFrame, g_displayListCursor and g_gameSession. */
#include "ui/n64c_hud.h"
#include "PORT/NATIVE_SPAN.H"

#if __SIZEOF_POINTER__ > 4
#define HUD_LIST_ROOT() GUEST_PTR(GUEST_GET(g_currentTaskFrame, Frame *)->commands, const void *)
#define HUD_LIST_CURSOR() GUEST_GET(g_displayListCursor, Gfx *)
#else
#define HUD_LIST_ROOT() GUEST_PTR(g_currentTaskFrame->commands, const void *)
#define HUD_LIST_CURSOR() g_displayListCursor
#endif

#define HUD_ANCHOR_LEFT N64C_HUD_LEFT
#define HUD_ANCHOR_RIGHT N64C_HUD_RIGHT
#define HUD_ANCHOR_TOP N64C_HUD_TOP
#define HUD_ANCHOR_BOTTOM N64C_HUD_BOTTOM

/* The damage, toxic, and frozen flash corners (sprite 520), measured from the view's centre by a signed x offset:
   each corner anchors to the edge on its offset's side without horizontal stretching, keeping the 4:3 inset on
   HUD LAYOUT CENTRE and moving to the screen or split panel corners on HUD LAYOUT CORNERS. */
#define HUD_ANCHOR_FLASH_FROM_CENTRE(offset) ((offset) < 0.0f ? N64C_HUD_LEFT : N64C_HUD_RIGHT)

/* An element of one player's view: a split screen keeps it in its panel. */
/* Each also writes the same span as a no-op tag of the game's own list (NATIVE_SPAN.H) while a native reader wants it, so
   the native list walker places the draws inside it with no interpreter to read the span from. */
#define HUD_ANCHOR_BEGIN(anchor)                                                                                      \
    do {                                                                                                              \
        int hudViews_ = ((TimingWorld *)&g_gameSession)->viewport.header.views.count;                                 \
        n64c_native_hud_begin((anchor), HUD_LIST_ROOT(), HUD_LIST_CURSOR(), hudViews_);                                  \
        NATIVE_SPAN_HUD_BEGIN((anchor), hudViews_ > 1);                                                               \
    } while (0)
/* An element of the whole screen, whatever the view count. */
#define HUD_SCREEN_ANCHOR_BEGIN(anchor)                                                                               \
    do {                                                                                                              \
        n64c_native_hud_begin((anchor), HUD_LIST_ROOT(), HUD_LIST_CURSOR(), 1);                                          \
        NATIVE_SPAN_HUD_BEGIN((anchor), 0);                                                                           \
    } while (0)
#define HUD_ANCHOR_END()                                                                                              \
    do {                                                                                                              \
        n64c_native_hud_end(HUD_LIST_CURSOR());                                                                          \
        NATIVE_SPAN(N64C_MARK_HUD_END, 0);                                                                            \
    } while (0)

#define HUD_BORDER_BEGIN(side)                                                                                        \
    do {                                                                                                              \
        n64c_native_border_begin((side), HUD_LIST_ROOT(), HUD_LIST_CURSOR());                                            \
        NATIVE_SPAN_BORDER_BEGIN(side);                                                                               \
    } while (0)
#define HUD_BORDER_END()                                                                                              \
    do {                                                                                                              \
        n64c_native_border_end(HUD_LIST_CURSOR());                                                                       \
        NATIVE_SPAN(N64C_MARK_BORDER_END, 0);                                                                         \
    } while (0)

/* One player's view of a split screen, around the draws of that view: views is the view count (one view has no panel),
   left and width the view's x span in colour image pixels. */
#define HUD_PANEL_BEGIN(views, left, width)                                                                           \
    do {                                                                                                              \
        n64c_native_panel_begin(HUD_LIST_ROOT(), HUD_LIST_CURSOR(), (views), (left), (left) + (width));                  \
        if ((views) > 1) {                                                                                            \
            NATIVE_SPAN_PANEL_BEGIN((left), (left) + (width));                                                        \
        }                                                                                                             \
    } while (0)
/* A pause page's window view is no panel: the interpreter skips it, so the span is not written for it either. */
#define HUD_PANEL_BEGIN_PLAYER(views, player, left, width)                                                            \
    do {                                                                                                              \
        n64c_native_panel_begin_player(HUD_LIST_ROOT(), HUD_LIST_CURSOR(), (views), (player), (left), (left) + (width)); \
        if ((views) > 1 && !n64c_native_span_panel_skipped()) {                                                       \
            NATIVE_SPAN_PANEL_BEGIN((left), (left) + (width));                                                        \
        }                                                                                                             \
    } while (0)
#define HUD_PANEL_END(views)                                                                                          \
    do {                                                                                                              \
        n64c_native_panel_end(HUD_LIST_ROOT(), HUD_LIST_CURSOR(), (views));                                              \
        if ((views) > 1) {                                                                                            \
            NATIVE_SPAN(N64C_MARK_PANEL_END, 0);                                                                      \
        }                                                                                                             \
    } while (0)
#endif
