#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef RSP_GEOMETRY_DRAWBLENDPARTS_H
#define RSP_GEOMETRY_DRAWBLENDPARTS_H
#include "TYPES.H"
struct TreeNode {
    unsigned int key;
    unsigned char padding[12];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr link10;
#else
#line 7
    struct TreeNode *link10;
#endif
#line 8
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr link14;
#else
#line 8
    struct TreeNode *link14;
#endif
#line 9
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr link18;
#else
#line 9
    struct TreeNode *link18;
#endif
#line 10
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr link1c;
#else
#line 10
    struct TreeNode *link1c;
#endif
#line 11
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RSP_GEOMETRY_DRAWBLENDPARTS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RSP_GEOMETRY_DRAWBLENDPARTS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
