#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef GAMECORE_LINK_H
#define GAMECORE_LINK_H
#include "TYPES.H"
struct WorldSectionCountView {
    char pad0[0x1500];
    s32 sectorCount;
};
struct WorldSectionResourceView {
    unsigned char padding_0[5384];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resource;
#else
#line 10
    s32 *resource;
#endif
#line 11
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_GAMECORE_LINK_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_GAMECORE_LINK_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
