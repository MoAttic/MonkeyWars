#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef AUDIO_LIST_AND_CHANNEL_VIEWS_H
#define AUDIO_LIST_AND_CHANNEL_VIEWS_H
#include "TYPES.H"
#include "COMMON/LISTNODE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
struct Lists {
    char pad0[4];
    AudioPendingFlagsNode first;
    char padB4[0x24];
    AudioPendingFlagsNode second;
};
struct AudioSpatialVoiceManagerView {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr scene;
#else
#line 13
    struct AudioScene *scene;
#endif
#line 14
    AudioPendingSoundLinks active;
    char padC[0xCC];
    AudioPendingSoundLinks free;
};
struct AudioVoiceListLinks {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev;
#else
#line 19
    void *prev;
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 20
    void *next;
#endif
#line 21
};
struct AudioSoundCell {
    s32 index;
    s32 pad4;
    s32 texture;
    s32 sequence;
    s32 frame;
    char pad14[0x44 - 0x14];
    char data[0xCC - 0x44];
};
struct AudioPriorityQueueManagerView {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr scene;
#else
#line 32
    s32 *scene;
#endif
#line 33
    LinkAudioWorldQueuePrioritizedSound active;
    char padC[0xCC];
    LinkAudioWorldQueuePrioritizedSound free;
};
struct LinkPair {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr first;
#else
#line 38
    void **first;
#endif
#line 39
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr second;
#else
#line 39
    void **second;
#endif
#line 40
};
struct Bytes12 {
    char bytes[12];
};
struct ChannelPitchMotionView {
    char pad0[0x10];
    Motion motion;
    Angles angles;
    char pad68[4];
    f32 pitch;
    f32 pitchStep;
    char pad74[0xB0 - 0x74];
    s32 presets;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_AUDIO_LIST_AND_CHANNEL_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_AUDIO_LIST_AND_CHANNEL_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
