#include "PORT/STORAGE_VIEW.H"
#include "PORT/PTR_OPS.H"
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
    void *window;
#line 21
    s32 reservedWord;
    SetupScreenModel models[5];
    void *list;
#line 24
    void *left;
#line 25
    s32 leftCount;
    void *right;
#line 27
    s32 rightCount;
    s32 screenState;
    s32 stateCountdown;
    void *text3E4;
#line 31
    void *widget301;
#line 32
    void *label;
#line 33
    void *widget310;
#line 34
    char text[64];
    s32 category;
    s32 selection;
    void *item;
#line 38
    void *widget30B;
#line 39
    void *widget30D;
#line 40
    void *widget35D;
#line 41
    void *widget30C;
#line 42
    void *widget2FE;
#line 43
    void *widget308;
#line 44
    void *widget300;
#line 45
    s32 pulsePhase;
    s32 controllerActivated;
    s32 reservedWord1;
    s32 reservedWord2;
    s32 reservedWord3;
} SetupScreen;
extern void *g_setupScreen;
/* The prior selection and pending-state words are one real two-word array. */
/* Actual loads in the US-rev1 constructor; not guessed constants. */
extern f32 g_setupFirstPreviewScale, g_setupFirstPreviewYOffset, g_setupFirstPreviewY, g_setupPreviewDepth;
extern f32 g_setupSecondPreviewScale, g_setupSecondPreviewX, g_setupSecondPreviewY;
#include "COMMON/VECTOR3.H"
extern s32 Frontend_InitModelPreviewTransform(StateFrontendInitModelPreviewTransform *, s32, CVector3, CVector3);
extern void Frontend_SetPreviewRotation(struct PreviewRotationView *, CVector3);
extern void Frontend_SetPreviewRotationSpeed(struct ModelPreviewRotationSpeedView *, CVector3);
#line 158
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
