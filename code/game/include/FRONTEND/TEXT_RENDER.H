#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FRONTEND_TEXT_RENDER_H
#define FRONTEND_TEXT_RENDER_H
#include "COMMON/WIDGETRECAT1A.H"

/* Text widget payload following the common widget bounds and transform. */
typedef struct TextWidget {
    char pad0[0x12];
    u16 flags;
    char pad14[0x18];
    u8 font, style, fontAlt, styleAlt, fontSelected, styleSelected;
    u16 align;
    s32 stringId;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr text;
#else
#line 13
    u8 *text;
#endif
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_TEXT_RENDER_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_TEXT_RENDER_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
