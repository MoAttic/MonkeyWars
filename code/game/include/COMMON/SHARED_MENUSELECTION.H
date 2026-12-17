#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SHARED_MENUSELECTION_H
#define COMMON_SHARED_MENUSELECTION_H
#include "TYPES.H"
typedef struct Shared_MenuSelection {
    u32 reservedWord;
    s8 index;
} Shared_MenuSelection;
typedef struct Shared_MenuHandle {
    u8 reservedPrefix[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 10
    struct SharedPlayer *owner;
#endif
#line 11
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr selection;
#else
#line 11
    Shared_MenuSelection *selection;
#endif
#line 12
} Shared_MenuHandle;
typedef struct Shared_MenuInput {
    u32 reservedPrefix[8];
    s32 buttons;
} Shared_MenuInput;

#include "COMMON/RUNTIME_DECLARATIONS.H"



/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SHARED_MENUSELECTION_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SHARED_MENUSELECTION_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
