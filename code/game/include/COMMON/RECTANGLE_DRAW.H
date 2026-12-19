#include "PORT/STORAGE_VIEW.H"
#ifndef COMMON_RECTANGLE_DRAW_H
#define COMMON_RECTANGLE_DRAW_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"

/* Five cached flag groups written together by Combine_ConfigurePrimitiveRenderFlags. */
extern unsigned char g_combineRenderSwitches[];
#define g_combineRenderSwitches STORAGE_VIEW(g_combineRenderSwitches, RecGobjinstSampleBoneTranslation)
extern s32 g_combineTextureTileMode;
extern s32 g_combineTextureRenderMode;
extern s32 g_combineRectangleColor;
extern s32 g_combineTexturedRectangleState;

void Combine_DrawClippedGradientQuad(f32 x, f32 y, f32 width, f32 height, u32 c0, u32 c1, u32 c2, u32 c3);
#if __SIZEOF_POINTER__ > 4
/* The same quad as one native tagged draw. 1 when it is drawn and the caller writes no guest commands, 0 when it is not. */
int Combine_DrawGradientQuadNative(f32 x, f32 y, f32 width, f32 height, u32 c0, u32 c1, u32 c2, u32 c3);
#endif
void N64Eng_GetClipBounds(s32 *left, s32 *top, s32 *right, s32 *bottom);
void Combine_DrawClippedImageRectangle(f32 x, f32 y, f32 unused, f32 width, f32 height, f32 u0, f32 v0, f32 u1, f32 v1, u32 color);
void Rect_DrawRect(f32 x, f32 y, f32 unused, f32 width, f32 height, u32 color);
#endif
