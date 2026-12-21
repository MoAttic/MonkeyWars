#ifndef GFX_TEXT_ONSCREEN_DRAWSCALEDMASKEDTILEGRID_H
#define GFX_TEXT_ONSCREEN_DRAWSCALEDMASKEDTILEGRID_H
#include "TYPES.H"
extern void OnScreen_SetupFillMode(void);
extern s32 OnScreen_DrawSpriteResource(s32 resourceId, s32 index, f32 screenX, f32 screenY, f32 scaleX, f32 scaleY, s32 scaled, u32 rgba);
#include "ui/hud.h"
void OnScreen_DrawFlashCorner(s32 index, const HudCorner *corner, u32 tint);
#endif
