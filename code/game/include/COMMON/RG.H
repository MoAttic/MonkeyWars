#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_RG_H
#define COMMON_RG_H
#include "TYPES.H"
struct MenuOptionLabel;
struct MenuOptionLabel {
    s8 pad0[8];
    s32 flags;
    s8 padC[8];
    void *text;
#line 10
};


extern void * g_menuToggleRow2EnabledText;
extern void * g_menuToggleRow2DisabledText;
extern void * g_menuToggleRow3EnabledText;
extern void * g_menuToggleRow3DisabledText;
extern void * g_menuToggleRow4EnabledText;
extern void * g_menuToggleRow4DisabledText;
extern void * g_menuToggleRow5EnabledText;
extern void * g_menuToggleRow5DisabledText;
extern void * g_menuToggleRow6EnabledText;
extern void * g_menuToggleRow6DisabledText;
extern void * g_menuToggleRow7EnabledText;
extern void * g_menuToggleRow7DisabledText;
extern void * g_menuToggleRow8EnabledText;
extern void * g_menuToggleRow8DisabledText;
extern void * g_menuToggleRow9EnabledText;
extern void * g_menuToggleRow9DisabledText;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
