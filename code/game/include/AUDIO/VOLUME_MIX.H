#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef AUDIO_VOLUME_MIX_H
#define AUDIO_VOLUME_MIX_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"

typedef struct AudioVolumeMix {
    s32 frame, reserved4;
    s32 left, right;
    u8 reserved10[0xC];
    f32 attenuation, baseAttenuation, spareAfterBaseAttenuation;
    s16 priority, channel;
    u8 reserved2C[8];
    CVector3 position;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tracked;
#else
#line 14
    void *tracked;
#endif
#line 15
    s8 curve;
    u8 reserved45[0x1F];
} AudioVolumeMix;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_AUDIO_VOLUME_MIX_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_AUDIO_VOLUME_MIX_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
