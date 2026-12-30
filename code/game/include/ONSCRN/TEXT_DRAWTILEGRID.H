#ifndef ONSCRN_TEXT_DRAWTILEGRID_H
#define ONSCRN_TEXT_DRAWTILEGRID_H
#include "TYPES.H"
#include "ui/hud.h"

void OnScreen_DrawFlashGrid(void *handle, s32 index, const HudCorner *corner, u32 tint);
void OnScreen_DrawIntensityTexture(s32 *pixels, s32 x, int y, s32 w, s32 h);
void OnScreen_DrawScaledIntensityTexture(u32 *pixels, f32 x, f32 y, u32 w, u32 h, f32 sx, f32 sy);
void OnScreen_DrawScaledMaskedImage(void *pixels, void *mask, float x, float y, int w, int h, float sx, float sy);
void OnScreen_DrawTextureWithOpacity(s32 *pixels, char *mask, s32 x, int y, s32 w, s32 h);
void Text_DrawTileGrid(void *handle, s32 index, s32 x, s16 y, f32 sx, f32 sy, s32 scaled);
void Text_DrawTileGridF(void *handle, s32 index, f32 start, f32 y, f32 sx, f32 sy, s32 scaled, u32 rgba, int language, int code);
void Text_RememberGlyph(void *handle, s32 index, int language, int code);
void Text_RememberGlyphCell(void *handle, s32 index, int language, int code, int cellWidth);
#endif
