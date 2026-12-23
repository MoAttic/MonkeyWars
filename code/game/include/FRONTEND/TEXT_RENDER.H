#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_TEXT_RENDER_H
#define FRONTEND_TEXT_RENDER_H
#include "COMMON/WIDGETRECAT1A.H"

/* Text widget payload following the common widget bounds and transform. */
typedef struct TextWidget {
    void *parent, *sibling, *child;
    s16 id;
    u16 kind, alphaAndPadding, flags;
    char pad14[0x18];
    u8 font, style, fontAlt, styleAlt, fontSelected, styleSelected;
    u16 align;
    s32 stringId;
    void *text;
#line 14
} TextWidget;

/* One queued glyph, with resolved position, dimensions and packed colour. */
typedef struct TextSprite {
    s32 color;
    f32 x, y, width, height;
    u16 glyph;
    u16 pad16;
} TextSprite;
/* Arena allocator, also used as a pointer-returning API by Image_EmitMatrix. */
extern void *ESmem_AllocateFrameHeapHigh(s32 size);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
