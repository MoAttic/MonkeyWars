#ifndef GFX_TEXT_ONSCREEN_GETFONTTEXTURE_H
#define GFX_TEXT_ONSCREEN_GETFONTTEXTURE_H
#include "TYPES.H"
/* Packed intensity font pixels installed by the resource loader. */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_onScreenFontTexture;
#else
#line 5
extern u8 *g_onScreenFontTexture;
#endif
extern u8 *OnScreen_GetFontTexture(void);
#endif
