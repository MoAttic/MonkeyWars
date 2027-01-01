#ifndef ONSCRN_ONSCRN_H
#define ONSCRN_ONSCRN_H
#include "COMMON/OBJRECAT18V6.H"
extern void OnScreen_DrawSpriteNumber(s32 value, f32 x, f32 y, f32 size, f32 scaleY, s32, s32 rightAlign, s32 minDigits, u32 rgba);
extern void OnScreen_SetupTextRendering(void);
extern void OnScreen_LoadTextTileModeOne(void);
extern void OnScreen_LoadTextTileModeTwo(void);
#endif
