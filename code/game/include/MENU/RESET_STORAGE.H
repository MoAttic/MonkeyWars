#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_RESET_STORAGE_H
#define MENU_RESET_STORAGE_H
#include "TYPES.H"
typedef struct {
    u8 padding_0[4];
    f32 closeDelay;
    u8 padding_8[884];
    s32 selectedIndex;
} ResetTimerStorage;
typedef struct {
    u8 padding_0[1688];
    void *controller;
#line 13
} ResetOwnerStorage;
typedef struct {
    u8 padding_0[176];
    s32 buttons;
} ResetFlagsStorage;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
