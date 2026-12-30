#ifndef GFX_TEXT_ONSCREEN_DRAWSCALEDMASKEDTILEGRID_H
#define GFX_TEXT_ONSCREEN_DRAWSCALEDMASKEDTILEGRID_H
#include "TYPES.H"
extern s32 OnScreen_DrawSpriteResource(s32 resourceId, s32 index, f32 screenX, f32 screenY, f32 scaleX, f32 scaleY, s32 scaled, u32 rgba);
#include "ui/hud.h"
void OnScreen_DrawFlashCorner(s32 index, const HudCorner *corner, u32 tint);

#include "COMMON/FONT_STYLE_AND_GLYPH_OPERATIONS.H"
void OnScreen_DrawFlareSpriteNative(s32 resourceId, s16 x, s16 y, f32 scaleX, f32 scaleY, const u8 env[4]);
void OnScreen_DrawTextWithShadow(u8 *text, f32 x, f32 y, f32 width, f32 height, s32 drawShadow, s32 alpha, s32 language);
void OnScreen_FillRectangle(s32 x0,s32 y0,s32 x1,s32 y1,u8 r,u8 g,u8 b,u8 a);
void OnScreen_GetImageEntry(OnScreenImageTableView **handle, s32 index, void **out, u8 *tag);
void OnScreen_SetSecondBarTarget(void *object, int value);
s32 OnScreen_StartFirstStatusBar(void *storage, void *owner, void *target);
void OnScreen_StartSecondStatusBar(void *storage, void *owner, void *target);
#endif
