#ifndef PORT_HUD_ANCHOR_H
#define PORT_HUD_ANCHOR_H
/* A HUD element declares the column and the row edge of the view its own code measures from: an x that starts at the
   left edge is HUD_ANCHOR_LEFT, a y that starts at the bottom edge is HUD_ANCHOR_BOTTOM, and a place taken from the
   middle is HUD_ANCHOR_CENTRE. The art keeps square pixels, so a pane taller than the art has rows to spare, and the row
   edge says where the art stands in them. An element that declares nothing stands about the middle of its pane. */
#include "ui/hud.h"
#include "ONSCRN/HUD_DRAW.H"
#include "PORT/HUD_TEXT_FIT.H"

#define HUD_ANCHOR_CENTRE HUD_CENTRE
#define HUD_ANCHOR_LEFT HUD_LEFT
#define HUD_ANCHOR_RIGHT HUD_RIGHT
#define HUD_ANCHOR_TOP HUD_TOP
#define HUD_ANCHOR_BOTTOM HUD_BOTTOM

/* The damage, toxic, and frozen flash corners (sprite 520), measured from the view's centre by a signed x offset:
   each corner anchors to the edge on its offset's side without horizontal stretching, keeping the 4:3 inset on
   HUD LAYOUT CENTRE and moving to the screen or split panel corners on HUD LAYOUT CORNERS. */
#define HUD_ANCHOR_FLASH_FROM_CENTRE(offset) ((offset) < 0.0f ? HUD_LEFT : HUD_RIGHT)
/* The row edge of a flash corner. The centred inset of HUD LAYOUT CENTRE stays about the middle of the view. */
#define HUD_ANCHOR_FLASH_ROW(offset, corners) \
    (!(corners) ? HUD_CENTRE : (offset) < 0.0f ? HUD_TOP : HUD_BOTTOM)

#define HUD_ANCHOR_BEGIN(column, row) Hud_AnchorBegin((column), (row))
#define HUD_ANCHOR_END() Hud_AnchorEnd()

/* One player's view of a split screen, around the draws of that view: views is the view count (one view has no panel),
   left, top, width and height the view's rectangle in reference pixels. Each panel is one HUD pass. */
#define HUD_PANEL_BEGIN_PLAYER(views, player, left, top, width, height) \
    Hud_PanelBegin((views), (player), (float)(left), (float)(top), (float)(width), (float)(height))
#define HUD_PANEL_END(views) Hud_PanelEnd(views)
/* The menus of one view of a split screen, drawn inside its panel. One view has no panel and no scale. */
#define HUD_PANEL_MENU_SCALE(views, width, height, referenceWidth, referenceHeight)                          \
    ((void)Hud_ContentScaleSet((views) > 1 ? Hud_MenuScale((float)(width), (float)(height),                  \
                                                           (float)(referenceWidth), (float)(referenceHeight)) \
                                           : 1.0f))
#endif
