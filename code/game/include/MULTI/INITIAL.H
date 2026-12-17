#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MULTI_INITIAL_H
#define MULTI_INITIAL_H
#include "COMMON/PLAYERRECAT64E.H"
#include "COMMON/ITEMRECAT20V1.H"

struct HolderMultiIsPlayerItemAvailable {
    char pad[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 8
    struct PlayerItemInventoryView *player;
#endif
#line 9
    char pad20[0x30 - 0x20];
    f32 fade;
    f32 alpha;
};
struct MultiplayerAvailabilityItem {
    s16 availability;
    u8 pad2[10];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr widget;
#else
#line 16
    struct Flagged *widget;
#endif
#line 17
};
struct MultiplayerItemAvailabilityView {
    char pad[0x14];
    s32 resource;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr def;
#else
#line 21
    struct ItemDef *def;
#endif
#line 22
};
struct ControllerPakDialogContext {
    u8 pad0[0x1C];
    s32 player;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr controller;
#else
#line 26
    ControllerPortView *controller;
#endif
#line 27
};
struct TypedMenuVariableView {
    char pad[0x14];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr variable;
#else
#line 30
    struct Variable *variable;
#endif
#line 31
};
extern s32 Initial_RequestTransitionWithPakDisabled(void *unused0, ControllerPortOwnerView *dialog);
extern s32 Initial_OpenDialogAfterTimerReset(void *unused0, Arg1Struct *dialog);
extern void Initial_ProbeMenuControllerPak(struct Shared_PakMenu *menu);
extern s32 Initial_OpenDialogWithControllerPak(void *unused0, ControllerPakDialogContext *dialog);
extern void Initial_EnableMenuControllerPak(void *menu);

extern s32 Initial_ReturnSuccess(void);
extern void Initial_SelectInitialController(void *unused0, struct GamePlayerListView *menu);
extern s32 Initial_RequestSessionTransition(void);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MULTI_INITIAL_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MULTI_INITIAL_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
