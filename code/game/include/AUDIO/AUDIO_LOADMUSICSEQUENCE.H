#ifndef AUDIO_AUDIO_LOADMUSICSEQUENCE_H
#define AUDIO_AUDIO_LOADMUSICSEQUENCE_H
#include "TYPES.H"
struct MusicFadeState {
    char pad[0x18];
    s32 playbackState;
    s32 fadeMode;
    s32 currentMidiVolume;
    s32 baseVolume;
    s32 requestedSequence;
    f32 volume;
    f32 fadeDuration;
    f32 fadeStep;
};
struct MusicStopState {
    unsigned char padding_0[20];
    u32 sequencePlayer; /* a guest word: unsigned, so a handle word is never sign extended into a pointer argument */
    unsigned char padding_18[16];
    s32 stopSentinel;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_AUDIO_AUDIO_LOADMUSICSEQUENCE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_AUDIO_AUDIO_LOADMUSICSEQUENCE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
