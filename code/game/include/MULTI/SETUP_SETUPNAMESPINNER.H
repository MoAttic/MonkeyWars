#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef MULTI_SETUP_SETUPNAMESPINNER_H
#define MULTI_SETUP_SETUPNAMESPINNER_H
#include "COMMON/MENURECAT20V1.H"
#include "COMMON/AIPROFILE.H"
/* Name-slot model a spinner menu points at: four 0x28-byte part records from +0x30, each with
   display flags at +0 (0x1800000 marks the highlighted slot). */
typedef struct NameSlotPart {
    u32 flags;
    char pad4[0x24];
} NameSlotPart;
typedef struct NameSlotModel {
    char pad0[0x30];
    NameSlotPart part[4];
} NameSlotModel;
struct NameSpinnerMenu {
    s16 state;
    char pad2[0xA];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr model;
#else
#line 18
    NameSlotModel *model;
#endif
#line 19
    char pad10[0xC];
    s32 id;
    s32 input;
};
struct PlayerOptionsEntry {
    s16 state;
    char pad2[0xA];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actor;
#else
#line 26
    struct ActorPakEnterPlayerOptions *actor;
#endif
#line 27
};
struct StyleMultiDrawNameCursor {
    char pad0[0x1C];
    s32 id;
    char pad20[0x10];
    f32 alpha;
    f32 fade;
};
struct NameSpinnerEntry {
    s32 value;
    f32 timer;
    s32 count;
    u8 text[12];
};
struct NameEditMenuContext {
    char pad[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr profileOwner;
#else
#line 43
    PlayerNameProfileView *profileOwner;
#endif
#line 44
};
struct Spinner {
    s32 value;
    f32 timer;
    s32 max;
    char name[12];
};
struct PlayerNameTextEntry {
    s32 length;
    s32 cursor;
    s32 count;
    char text[12];
};
extern void Setup_SetupNameSpinner(NameSpinnerMenu *menu);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_MULTI_SETUP_SETUPNAMESPINNER_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_MULTI_SETUP_SETUPNAMESPINNER_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
