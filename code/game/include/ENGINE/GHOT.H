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
    u8 bytes[];
};
/* The attachment table header (actor definition pack section): 4 + 106 = 110, padded to 112. The bytes start at 110. */
_Static_assert(sizeof(struct AttachmentTable) == 112, "attachment table record");
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "COMMON/OBJRECAT4V7.H"
#include "COMMON/LEVEL_ACTOR.H"
struct MatrixF;
void Ghot_DispatchAttachmentEffects(ModelAttachmentEffect *effectAttachments, s32 attachmentsRemaining, struct MatrixF *attachmentMatrices, LevelActor *actor, AttachmentTable *attachmentNodes);
#endif
