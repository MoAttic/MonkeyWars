#ifndef COMMON_MENU_UI_PROVIDERS_H
#define COMMON_MENU_UI_PROVIDERS_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
typedef struct MenuOptionBox {
    s32 reservedWord;
    s32 width;
    s32 height;
    f32 scaleX;
    f32 scaleY;
    s32 left;
    s32 right;
    s32 top;
} MenuOptionBox;
#include "COMMON/MENU_MATCH_GLOBALS.H"
extern f32 g_menuSpriteAlphaScale;
extern void OnScreen_DrawBevelBox(s32, s32, s32, s32, s32, s32, s32, s32, s32, s32);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENU_UI_PROVIDERS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENU_UI_PROVIDERS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
