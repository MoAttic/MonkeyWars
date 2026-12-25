#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_OPTION_AND_TEXT_LAYER_VIEWS_H
#define MENU_OPTION_AND_TEXT_LAYER_VIEWS_H
#include <stddef.h>
#include "TYPES.H"
struct TextBoundsFont {
    s32 kind;
    f32 width;
    f32 height;
    f32 scaleX; /* +0x0C */
    f32 scaleY; /* +0x10 */
    u8 shadow; /* +0x14: 1 draws the drop shadow */
    u8 color0; /* +0x15 */
    u8 color1;
    u8 color2;
    u8 color3;
    u8 color4;
    u8 color5; /* +0x1A */
    u8 pad1B;
};
_Static_assert(sizeof(struct TextBoundsFont) == 28, "menu font style record");
_Static_assert(offsetof(struct TextBoundsFont, scaleX) == 0x0C, "menu font style record");
_Static_assert(offsetof(struct TextBoundsFont, color5) == 0x1A, "menu font style record");
struct TextBoundsRecord23 {
    char pad0[0x24];
    s32 width;
    s32 height;
};
/* The text bounds record of a font resource (font pack section): 36 + 8 = 44 bytes. */
_Static_assert(sizeof(struct TextBoundsRecord23) == 44, "text bounds record");
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
