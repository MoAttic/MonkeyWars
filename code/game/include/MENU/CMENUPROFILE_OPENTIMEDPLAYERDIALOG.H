#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_CMENUPROFILE_OPENTIMEDPLAYERDIALOG_H
#define MENU_CMENUPROFILE_OPENTIMEDPLAYERDIALOG_H
#include "TYPES.H"
struct MenuCMenuProfileUpdateProfileModeLabel {
    char pad[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr owner;
#else
#line 6
    struct OwnerCMenuProfileUpdateProfileModeLabel *owner;
#endif
#line 7
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_CMENUPROFILE_OPENTIMEDPLAYERDIALOG_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_CMENUPROFILE_OPENTIMEDPLAYERDIALOG_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
