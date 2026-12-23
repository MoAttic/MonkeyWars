#include "PORT/PTR_OPS.H"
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
/* One effect binding of the model attachment table (actor definition pack section): 20 bytes. */
_Static_assert(sizeof(struct AttachmentEffectBinding) == 20, "attachment effect binding record");
struct ModelAttachmentEffect {
    char pad0[0xC];
    u32 effectMask;
    u16 bone;
    u16 reserved;
};
/* One attachment effect of a model resource (model pack section): 20 bytes. */
_Static_assert(sizeof(struct ModelAttachmentEffect) == 20, "model attachment effect record");
struct AttachmentTable {
    s32 stride;
    u8 pad4[0x6A];
    u8 bytes[1];
};
/* The attachment table header and its first byte (actor definition pack section): 4 + 106 + 1 padded to 112. */
_Static_assert(sizeof(struct AttachmentTable) == 112, "attachment table record");
struct AttachmentEffectActorView {
    char pad0[0x18];
    void *definition;
#line 26
    char pad18[0x188];
    s8 action;
    char pad1A4[0xB];
    f32 effectThresholdValue;
    char pad1B0[0x24];
    void *player;
#line 32
    char pad1D8[0x6C];
    Triple attachmentPosition;
    Triple attachmentDirection;
    Triple secondaryAttachmentPosition;
    char pad268[0x74];
    s32 attachmentEffectMask;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
