#include "PORT/PTR_OPS.H"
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
    void *resource;
#line 11
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
