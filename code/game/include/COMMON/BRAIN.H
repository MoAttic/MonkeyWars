#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_BRAIN_H
#define COMMON_BRAIN_H
#include "TYPES.H"

struct SharedPlayer;
struct Actor;
struct Behaviour;

/* Computer-player state shared by the frame, pursuit and close-attack updates. */
typedef struct Brain {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 11
    struct SharedPlayer *player;
#endif
#line 12
    s32 start; /* 0x4 */
    s32 route; /* 0x8 */
    s32 destination; /* 0xC */
    s32 node; /* 0x10 */
    s32 w14;
    char pad18[0x64 - 0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 18
    struct Actor *target; /* 0x64 */
#endif
#line 19
    char pad68[0xBC - 0x68];
    s32 unkBC;
    char padC0[0x1BC - 0xC0];
    s32 unk1BC;
    char pad1C0[8];
    s32 unk1C8;
    char pad1CC[0x1F0 - 0x1CC];
    f32 clearance[8];
    char pad210[8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr behaviour;
#else
#line 28
    struct Behaviour *behaviour; /* 0x218 */
#endif
#line 29
    char pad21C[4];
    s32 state; /* 0x220: close-attack state */
    s32 unk224;
    s32 unk228;
    char pad22C[4];
    s32 combat;
    char pad234[4];
    s32 unk238;
    s32 w23C;
    s32 w240;
    f32 tracking[8]; /* 0x244..0x260: reset together */
    char pad264[0x28C - 0x264];
    s32 unk28C;
    char pad290[0x2D8 - 0x290];
    s32 timer;
    s32 pattern;
    s32 distance;
    s32 unk2E4;
    s32 unk2E8;
    s32 unk2EC;
    char pad2F0[0x318 - 0x2F0];
    s32 frames;
    s32 visible;
    s32 fireTimer;
    s32 cooldown; /* 0x324 */
    s32 unk328;
    s32 unk32C;
} Brain;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_BRAIN_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_BRAIN_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
