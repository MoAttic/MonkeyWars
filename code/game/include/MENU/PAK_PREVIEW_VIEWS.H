#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MENU_PAK_PREVIEW_VIEWS_H
#define MENU_PAK_PREVIEW_VIEWS_H
#include "TYPES.H"
struct PakControllerRequestView {
    char pad[0x20];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr inner;
#else
#line 6
    struct ControllerButtonFlagsView *inner;
#endif
#line 7
};
struct PakPreviewSelectionView {
    char pad[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 10
    struct TargetPakDisablePreviewSelection *target;
#endif
#line 11
};
struct PakChannelResultView {
    char pad[0x1C];
    s32 result;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr inner;
#else
#line 15
    struct PakMenuSlot *inner;
#endif
#line 16
};
/* The pak preview block g_controllerPakSnapshotPayload: a position, a packed value and the colour depth. */
struct PakPreview {
    char pad0[0xC];
    f32 x;
    f32 y;
    f32 z;
    char pad18[0x1C - 0x18];
    s32 value; /* shown shifted down eight bits */
    char pad20[0x24 - 0x20];
    s32 handle;
    char pad28[0x90 - 0x28];
    unsigned int depth;
};
struct PakSelectedPromptView {
    char pad[0x1C];
    s32 first;
    s32 second;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resource;
#else
#line 34
    void *resource;
#endif
#line 35
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MENU_PAK_PREVIEW_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MENU_PAK_PREVIEW_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
