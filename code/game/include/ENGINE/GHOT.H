#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef ENGINE_GHOT_H
#define ENGINE_GHOT_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"

struct AttachmentEffectBinding {
    u32 effectMask;
    u16 boneIndex;
    char pad4[0xE];
};
struct ModelAttachmentEffect {
    char pad0[0xC];
    u32 effectMask;
    u16 bone;
    u16 reserved;
};
struct AttachmentTable {
    s32 stride;
    u8 pad4[0x6A];
    u8 bytes[1];
};
struct AttachmentEffectActorView {
    char pad0[0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr definition;
#else
#line 25
    s32 *definition;
#endif
#line 26
    char pad18[0x188];
    s8 action;
    char pad1A4[0xB];
    f32 effectThresholdValue;
    char pad1B0[0x24];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 31
    PlayerWeaponStateView *player;
#endif
#line 32
    char pad1D8[0x6C];
    Triple attachmentPosition;
    Triple attachmentDirection;
    Triple secondaryAttachmentPosition;
    char pad268[0x74];
    s32 attachmentEffectMask;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_ENGINE_GHOT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_ENGINE_GHOT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
