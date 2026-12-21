#ifndef MENU_GFX_RECT_H
#define MENU_GFX_RECT_H
#include "COMMON/TEXTURE.H"

extern void Rect_ResetRenderState(void);

int Rect_ClipAxis(f32 *start, f32 *end, f32 *u, f32 *v, f32 low, f32 high);
#endif
