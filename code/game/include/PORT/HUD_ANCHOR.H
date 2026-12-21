#ifndef PORT_HUD_ANCHOR_H
#define PORT_HUD_ANCHOR_H
/* A HUD element declares the view edge it is placed from. The renderer places a HUD pass in the solved view of its
   player (R_HudBegin), so the edge only has to name a real side. The anchor is the base the element's own code measures
   from: an x that starts at view->x is HUD_ANCHOR_LEFT, an x that starts at view->x + view->width is HUD_ANCHOR_RIGHT,
   and a centred or projected element declares nothing. */
#include "ui/hud.h"
#include "ONSCRN/HUD_DRAW.H"

#define HUD_ANCHOR_LEFT HUD_LEFT
#define HUD_ANCHOR_RIGHT HUD_RIGHT
#define HUD_ANCHOR_TOP HUD_TOP
#define HUD_ANCHOR_BOTTOM HUD_BOTTOM

/* The damage, toxic, and frozen flash corners (sprite 520), measured from the view's centre by a signed x offset:
   each corner anchors to the edge on its offset's side without horizontal stretching, keeping the 4:3 inset on
   HUD LAYOUT CENTRE and moving to the screen or split panel corners on HUD LAYOUT CORNERS. */
#define HUD_ANCHOR_FLASH_FROM_CENTRE(offset) ((offset) < 0.0f ? HUD_LEFT : HUD_RIGHT)

#define HUD_ANCHOR_BEGIN(anchor) Hud_AnchorCheck(anchor)
#define HUD_SCREEN_ANCHOR_BEGIN(anchor) Hud_AnchorCheck(anchor)
#define HUD_ANCHOR_END() Hud_AnchorCheck(0)

#define HUD_BORDER_BEGIN(side) Hud_AnchorCheck(side)
#define HUD_BORDER_END() Hud_AnchorCheck(0)

/* One player's view of a split screen, around the draws of that view: views is the view count (one view has no panel),
   left and width the view's x span in reference pixels. Each panel is one HUD pass. */
#define HUD_PANEL_BEGIN(views, left, width) Hud_PanelBegin((views), 0, (float)(left), (float)(width))
#define HUD_PANEL_BEGIN_PLAYER(views, player, left, width) \
    Hud_PanelBegin((views), (player), (float)(left), (float)(width))
#define HUD_PANEL_END(views) Hud_PanelEnd(views)
#endif
