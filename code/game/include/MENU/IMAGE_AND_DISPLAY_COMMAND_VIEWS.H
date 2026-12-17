#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pixels;
#else
#line 10
    s32 *pixels;
#endif
#line 11
};
struct Command {
    unsigned words[2];
};
union Vtx10 {
    Vtx_t v;
    Vtx_tn n;
    s64 force_structure_alignment;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_IMAGE_AND_DISPLAY_COMMAND_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_IMAGE_AND_DISPLAY_COMMAND_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
