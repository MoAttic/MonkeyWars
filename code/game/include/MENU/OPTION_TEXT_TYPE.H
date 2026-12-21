#include "PORT/PTR_OPS.H"
#line 1
#ifndef MENU_OPTION_TEXT_TYPE_H
#define MENU_OPTION_TEXT_TYPE_H
#include "TYPES.H"
typedef struct ToggleRowTextView ToggleRowTextView;
struct ToggleRowTextView {
    s32 toggleRow;
    char pad0[0x10];
    void *text;
#line 9
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
