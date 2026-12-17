#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_OPTION_TEXT_TYPE_H
#define MENU_OPTION_TEXT_TYPE_H
#include "TYPES.H"
typedef struct ToggleRowTextView ToggleRowTextView;
struct ToggleRowTextView {
    s32 toggleRow;
    char pad0[0x10];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr text;
#else
#line 8
    char **text;
#endif
#line 9
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_OPTION_TEXT_TYPE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_OPTION_TEXT_TYPE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
