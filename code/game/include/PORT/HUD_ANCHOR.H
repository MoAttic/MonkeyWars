#ifndef PORT_HUD_ANCHOR_H
#define PORT_HUD_ANCHOR_H
/* A HUD element declares the view edge it is placed from, and a view border rectangle declares its side, around the
   display list it writes (shim/n64c_hud.h). The widescreen renderer then moves the element into the pillar beside that
   edge. It reads nothing from where or how wide a draw is.

   The anchor is the base the element's own code measures from: an x that starts at view->x is HUD_ANCHOR_LEFT, an x
   that starts at view->x + view->width is HUD_ANCHOR_RIGHT, and a centred or projected element declares nothing.

   Enhanced edition only (RAGE_NATIVE_SETTINGS): the 1:1 edition expands every macro to nothing, so a call can sit on an
   existing source line and leave the original debug locations. Including files need Frame, TimingWorld,
   g_currentTaskFrame, g_displayListCursor and g_gameSession. */
#if RAGE_NATIVE_SETTINGS
#include "ui/n64c_hud.h"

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

/* The damage and hurt flash corners, measured from the view's centre by a signed x offset, are an overlay of the whole
   view: a single view stretches them edge to edge on a widescreen target, and a split screen panel places each corner
   at the edge on its offset's side (a negative offset is the left edge's, any other the right edge's). */
#define HUD_ANCHOR_FLASH_FROM_CENTRE(offset) ((offset) < 0.0f ? N64C_HUD_STRETCH_LEFT : N64C_HUD_STRETCH_RIGHT)

/* An element of one player's view: a split screen keeps it in its panel. */
#define HUD_ANCHOR_BEGIN(anchor) \
    n64c_f3d_hud_begin((anchor), HUD_LIST_ROOT(), HUD_LIST_CURSOR(), ((TimingWorld *)&g_gameSession)->viewport.header.views.count)
/* An element of the whole screen, whatever the view count. */
#define HUD_SCREEN_ANCHOR_BEGIN(anchor) n64c_f3d_hud_begin((anchor), HUD_LIST_ROOT(), HUD_LIST_CURSOR(), 1)
#define HUD_ANCHOR_END() n64c_f3d_hud_end(HUD_LIST_CURSOR())

#define HUD_BORDER_BEGIN(side) n64c_f3d_border_begin((side), HUD_LIST_ROOT(), HUD_LIST_CURSOR())
#define HUD_BORDER_END() n64c_f3d_border_end(HUD_LIST_CURSOR())

/* One player's view of a split screen, around the draws of that view: views is the view count (one view has no panel),
   left and width the view's x span in colour image pixels. */
#define HUD_PANEL_BEGIN(views, left, width) \
    n64c_f3d_panel_begin(HUD_LIST_ROOT(), HUD_LIST_CURSOR(), (views), (left), (left) + (width))
#define HUD_PANEL_END(views) n64c_f3d_panel_end(HUD_LIST_ROOT(), HUD_LIST_CURSOR(), (views))
#else
#define HUD_ANCHOR_BEGIN(anchor) ((void)0)
#define HUD_SCREEN_ANCHOR_BEGIN(anchor) ((void)0)
#define HUD_ANCHOR_END() ((void)0)
#define HUD_BORDER_BEGIN(side) ((void)0)
#define HUD_BORDER_END() ((void)0)
#define HUD_ANCHOR_FLASH_FROM_CENTRE(offset) 0
#define HUD_PANEL_BEGIN(views, left, width) ((void)0)
#define HUD_PANEL_END(views) ((void)0)
#endif
#endif
