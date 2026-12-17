#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_PAK_MENU_ENTRIES_H
#define MENU_PAK_MENU_ENTRIES_H
#include "TYPES.H"
struct MenuCursorNavigationView {
    s16 cursor;
    char pad2[0xA];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr entries;
#else
#line 7
    struct PakMenuChoiceEntry *entries;
#endif
#line 8
    s32 count;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_PAK_MENU_ENTRIES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_PAK_MENU_ENTRIES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
