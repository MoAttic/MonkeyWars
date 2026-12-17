#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_ITEMRECAT24_H
#define MENU_ITEMRECAT24_H
#include "COMMON/ITEMRECAT20V1.H"
struct PakActionPromptItemView;
typedef struct PakActionPromptItemView PakActionPromptItemView;




struct PakActionPromptItemView;
struct PakActionPromptItemView {
    char pad[0x1C];
    int x;
    int y;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr label;
#else
#line 15
    char *label;
#endif
#line 16
};







extern unsigned char g_controllerPakPreviewNameLastCharacter;






struct MenuPromptKindView;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_ITEMRECAT24_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_ITEMRECAT24_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
