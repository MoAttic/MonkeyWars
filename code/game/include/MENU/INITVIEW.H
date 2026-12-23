#ifndef MENU_INITVIEW_H
#define MENU_INITVIEW_H
#include "TYPES.H"

typedef struct InitView { char pad0[4]; u32 flags; char pad8[0xF4]; f32 x, y, z; } InitView;
_Static_assert(sizeof(InitView) == 264, "pack record");

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
