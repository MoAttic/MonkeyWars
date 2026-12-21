#ifndef GFX_TEXT_ONSCREEN_GETFONTTEXTURE_H
#define GFX_TEXT_ONSCREEN_GETFONTTEXTURE_H
#include "TYPES.H"
/* Packed intensity font pixels installed by the resource loader. */
extern void *g_onScreenFontTexture;
extern u8 *OnScreen_GetFontTexture(void);
#endif
