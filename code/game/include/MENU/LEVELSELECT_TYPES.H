#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_LEVELSELECT_TYPES_H
#define MENU_LEVELSELECT_TYPES_H
#include "TYPES.H"

typedef struct LevelSelectDescriptor {
    u8 reservedPrefix[0x2D8];
    u32 flags;
} LevelSelectDescriptor;

typedef struct LevelSelectOwner {
    u32 reservedPrefix[3];
    void *descriptor;
#line 13
} LevelSelectOwner;

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
