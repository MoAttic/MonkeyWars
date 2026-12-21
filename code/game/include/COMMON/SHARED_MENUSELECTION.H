#include "PORT/PTR_OPS.H"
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
    void *owner;
#line 11
    void *selection;
#line 12
} Shared_MenuHandle;
typedef struct Shared_MenuInput {
    u32 reservedPrefix[8];
    s32 buttons;
} Shared_MenuInput;

#include "COMMON/RUNTIME_DECLARATIONS.H"



#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
