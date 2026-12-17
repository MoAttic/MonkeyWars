#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef AUDIO_SONG_PLAYER_VIEWS_H
#define AUDIO_SONG_PLAYER_VIEWS_H
#include "TYPES.H"
struct SongHeader {
    u32 tempo;
    u16 volume;
};
struct DialogGroupPlayer {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bank;
#else
#line 9
    struct BankAudioStartDialogGroup *bank;
#endif
#line 10
    s32 request;
    s32 state;
    s32 group;
    s32 song;
    s32 speed;
    s32 volume;
    char pad1C[2];
    s16 id;
};
struct DialogPlaybackPlayer {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bank;
#else
#line 20
    struct Bank *bank;
#endif
#line 21
    char pad4[4];
    u32 state;
    s32 loop;
    s32 song;
    s32 speed;
    char pad18[3];
    u8 priority;
    char pad1C[2];
    s16 id;
    f32 tempoScale;
    f32 volume;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_AUDIO_SONG_PLAYER_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_AUDIO_SONG_PLAYER_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
