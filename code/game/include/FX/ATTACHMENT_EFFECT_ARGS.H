#ifndef FX_ATTACHMENT_EFFECT_ARGS_H
#define FX_ATTACHMENT_EFFECT_ARGS_H
#include "TYPES.H"

/* Eight-byte attachment effect payload. The event dispatcher writes halfwords
 * at 0/2 and bytes at 4/5/6/7, then passes the two words by value. This is the
 * bounded call payload, distinct from the larger persistent EffectParams. */
typedef struct AttachmentEffectFields {
    s16 lifeBase;
    s16 lifeRange;
    s8 chance;
    s8 modifier;
    s8 countBase;
    s8 countRange;
} AttachmentEffectFields;

/* The same payload is transported as two O32 words; this standard C union
 * gives it the measured four-byte alignment without compiler attributes. */
typedef union AttachmentEffectArgs {
    AttachmentEffectFields fields;
    s32 words[2];
} AttachmentEffectArgs;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FX_ATTACHMENT_EFFECT_ARGS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FX_ATTACHMENT_EFFECT_ARGS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
