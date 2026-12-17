#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_RG_H
#define COMMON_RG_H
#include "TYPES.H"
struct MenuOptionLabel;
struct MenuOptionLabel {
    s8 pad0[8];
    s32 flags;
    s8 padC[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr text;
#else
#line 9
    s32 *text;
#endif
#line 10
};


extern GUEST_FIELD(void *) g_menuToggleRow2EnabledText;
extern GUEST_FIELD(void *) g_menuToggleRow2DisabledText;
extern GUEST_FIELD(void *) g_menuToggleRow3EnabledText;
extern GUEST_FIELD(void *) g_menuToggleRow3DisabledText;
extern GUEST_FIELD(void *) g_menuToggleRow4EnabledText;
extern GUEST_FIELD(void *) g_menuToggleRow4DisabledText;
extern GUEST_FIELD(void *) g_menuToggleRow5EnabledText;
extern GUEST_FIELD(void *) g_menuToggleRow5DisabledText;
extern GUEST_FIELD(void *) g_menuToggleRow6EnabledText;
extern GUEST_FIELD(void *) g_menuToggleRow6DisabledText;
extern GUEST_FIELD(void *) g_menuToggleRow7EnabledText;
extern GUEST_FIELD(void *) g_menuToggleRow7DisabledText;
extern GUEST_FIELD(void *) g_menuToggleRow8EnabledText;
extern GUEST_FIELD(void *) g_menuToggleRow8DisabledText;
extern GUEST_FIELD(void *) g_menuToggleRow9EnabledText;
extern GUEST_FIELD(void *) g_menuToggleRow9DisabledText;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_RG_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_RG_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
