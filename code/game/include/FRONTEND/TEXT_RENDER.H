#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_TEXT_RENDER_H
#define FRONTEND_TEXT_RENDER_H
#include "COMMON/WIDGETRECAT1A.H"

/* One queued glyph, with resolved position, dimensions and packed colour. */
typedef struct TextSprite {
    s32 color;
    f32 x, y, width, height;
    u16 glyph;
    u16 pad16;
} TextSprite;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
