#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_MENU_SCREEN_SETUP_H
#define COMMON_MENU_SCREEN_SETUP_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJECTRECAT28.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHARED_MENUREPLY.H"
/* Native model calls copy three 32-bit words by value. The float view
 * preserves the actual coordinate bits through that owning word contract. */
typedef union SetupModelVector { CVector3 value; Triple words; } SetupModelVector;
/* Five retained model records start at +8, with native stride 0xC0. */
typedef union SetupScreenModel {
    StateFrontendInitModelPreviewTransform initial;
    struct PreviewRotationView rotation;
    struct ModelPreviewRotationSpeedView offset;
    u8 record[192];
} SetupScreenModel;
typedef struct SetupScreen {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr window;
#else
#line 20
    void *window;
#endif
#line 21
    s32 reservedWord;
    SetupScreenModel models[5];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr list;
#else
#line 23
    void *list;
#endif
#line 24
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr left;
#else
#line 24
    MenuWidget *left;
#endif
#line 25
    s32 leftCount;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr right;
#else
#line 26
    MenuWidget *right;
#endif
#line 27
    s32 rightCount;
    s32 screenState;
    s32 stateCountdown;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr text3E4;
#else
#line 30
    void *text3E4;
#endif
#line 31
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget301;
#else
#line 31
    MenuWidget *widget301;
#endif
#line 32
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr label;
#else
#line 32
    MenuWidget *label;
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget310;
#else
#line 33
    MenuWidget *widget310;
#endif
#line 34
    char text[64];
    s32 category;
    s32 selection;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr item;
#else
#line 37
    MenuWidget *item;
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget30B;
#else
#line 38
    MenuWidget *widget30B;
#endif
#line 39
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget30D;
#else
#line 39
    MenuWidget *widget30D;
#endif
#line 40
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget35D;
#else
#line 40
    MenuWidget *widget35D;
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget30C;
#else
#line 41
    MenuWidget *widget30C;
#endif
#line 42
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget2FE;
#else
#line 42
    MenuWidget *widget2FE;
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget308;
#else
#line 43
    MenuWidget *widget308;
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget300;
#else
#line 44
    MenuWidget *widget300;
#endif
#line 45
    s32 pulsePhase;
    s32 controllerActivated;
    s32 reservedWord1;
    s32 reservedWord2;
    s32 reservedWord3;
} SetupScreen;
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_setupScreen;
#else
#line 149
extern GUEST_PTR_FIELD(void *) g_setupScreen;
#define g_setupScreen STORAGE_VIEW(g_setupScreen, SetupScreen *)
#endif
/* The prior selection and pending-state words are one real two-word array. */
/* Actual loads in the US-rev1 constructor; not guessed constants. */
extern f32 g_setupFirstPreviewScale, g_setupFirstPreviewYOffset, g_setupFirstPreviewY, g_setupPreviewDepth;
extern f32 g_setupSecondPreviewScale, g_setupSecondPreviewX, g_setupSecondPreviewY;
#include "COMMON/VECTOR3.H"
extern s32 Frontend_InitModelPreviewTransform(StateFrontendInitModelPreviewTransform *, s32, CVector3, CVector3);
extern void Frontend_SetPreviewRotation(struct PreviewRotationView *, CVector3);
extern void Frontend_SetPreviewRotationSpeed(struct ModelPreviewRotationSpeedView *, CVector3);
#line 158
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENU_SCREEN_SETUP_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_MENU_SCREEN_SETUP_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
