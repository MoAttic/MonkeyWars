#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef AUDIO_PLAYER_STATE_AND_PARAMETERS_H
#define AUDIO_PLAYER_STATE_AND_PARAMETERS_H
#include "TYPES.H"
struct AudioParamsD844 {
    s32 count38, count1C;
    u8 kind;
    u8 pad9[3];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr context;
#else
#line 8
    struct AudioHeapD844 *context;
#endif
#line 9
    s32 value10, value14, value18;
};
struct AudioStateD844 {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr root;
#else
#line 12
    struct AudioRootD844 *root;
#endif
#line 13
    char pad4[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr allocation;
#else
#line 14
    void *allocation;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 15
    void *player;
#endif
#line 16
    s32 mode, flags, unused20, timer, index, unused2C;
    f32 first, second;
    s32 counter;
    f32 third, fourth;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_AUDIO_PLAYER_STATE_AND_PARAMETERS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_AUDIO_PLAYER_STATE_AND_PARAMETERS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
