#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_IMAGE_AND_DISPLAY_COMMAND_VIEWS_H
#define MENU_IMAGE_AND_DISPLAY_COMMAND_VIEWS_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct SwizzledImageView {
    char pad0[8];
    s16 width;
    s16 height;
    char padC[0xC];
    void *pixels;
#line 11
};

union Vtx10 {
    Vtx_t v;
    Vtx_tn n;
    s64 force_structure_alignment;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
