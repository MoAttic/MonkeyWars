#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_PAK_MENU_ENTRIES_H
#define MENU_PAK_MENU_ENTRIES_H
#include "TYPES.H"
struct MenuCursorNavigationView {
    s16 cursor;
    char pad2[0xA];
    void *entries;
#line 8
    s32 count;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
