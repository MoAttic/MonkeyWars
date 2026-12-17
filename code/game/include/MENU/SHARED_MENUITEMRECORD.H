#ifndef MENU_SHARED_MENUITEMRECORD_H
#define MENU_SHARED_MENUITEMRECORD_H
#include "TYPES.H"
#include "COMMON/TRIPLE.H"
typedef struct Shared_MenuItemRecord Shared_MenuItemRecord;
struct Shared_MenuItemRecord {
    s32 index;
    s32 enabled;
    f32 angle;
    s32 image;
    f32 value;
};
typedef struct Shared_MenuItemList Shared_MenuItemList;
struct Shared_MenuItemList {
    u32 unknown00[7];
    Shared_MenuItemRecord records[4];
    s32 selection;
};

extern f32 g_teamWheelInitialSlotScale;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_SHARED_MENUITEMRECORD_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_SHARED_MENUITEMRECORD_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
