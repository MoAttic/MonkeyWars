#include "PORT/PTR_OPS.H"
#line 1
#ifndef RENDER_LINKED_DRAWTEXTUREDRIBBON_H
#define RENDER_LINKED_DRAWTEXTUREDRIBBON_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct TexturedRibbonResourceView {
    unsigned char padding_0[8];
    f32 total;
    unsigned char padding_C[16];
    u8 kind;
};
/* The textured ribbon resource of an effect pack (swoosh pack section): 8 + 4 + 16 + 1 padded to 32 bytes. */
_Static_assert(sizeof(struct TexturedRibbonResourceView) == 32, "textured ribbon resource record");
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
