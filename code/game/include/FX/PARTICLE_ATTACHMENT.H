#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FX_PARTICLE_ATTACHMENT_H
#define FX_PARTICLE_ATTACHMENT_H
#include "TYPES.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
/* Attachment view of the existing collision state: ROM pointer at0,
 * draw-frame selector at0x14; the scene vector begins at0x08. */
typedef struct ParticleAttachmentState {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr current;
#else
#line 8
    Shared_ParticleTarget *current;
#endif
#line 9
    s32 reserved4;
    CVector3 origin;
    s32 frame;
    char reserved18[0x66];
    u8 mode;
    char reserved7F[0x88 - 0x7F];
    s32 pointHit;
    char reserved8C[0x4];
    CVector3 pointHitPosition;
    s32 materialHit;
    CVector3 materialHitPosition;
    char reservedAC[0x4];
    s32 surfaceHitKind;
    s32 spaceHit;
    CVector3 spaceHitPosition;
    s32 typedHit;
    CVector3 typedHitPosition;
    char reservedD4[0x4];
    CVector3 direction;
    char reservedE4[0xC];
    CVector3 point;
} ParticleAttachmentState;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FX_PARTICLE_ATTACHMENT_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FX_PARTICLE_ATTACHMENT_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
