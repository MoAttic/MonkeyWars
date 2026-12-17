#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef RENDER_PLAYERAI_H
#define RENDER_PLAYERAI_H
#include "TYPES.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
struct Shared_ReactionSource {
    u8 kind;
    char pad0[0x3];
    u16 type;
    char pad4[0x2];
    f32 positionX;
    char pad8[0x4];
    f32 positionZ;
    char pad10[0xEC];
    s32 flags;
    char pad100[0x28];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr projectileOwner;
#else
#line 16
    Shared_ReactionPlayer *projectileOwner;
#endif
#line 17
    char pad12C[0xA8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 18
    Shared_ReactionPlayer *player;
#endif
#line 19
};
struct Shared_ReactionAttribution {
    u8 kind;
    char pad0[0x3];
    u16 type;
    char pad4[0xFA];
    s32 flags;
    char pad100[0xD4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr creditedPlayer;
#else
#line 27
    Shared_ReactionPlayerIndex * creditedPlayer;
#endif
#line 28
};
struct Shared_ReactionMatchState {
    char pad0[0x18B4];
    s32 flagModeEnabled;
};
struct Shared_ReactionObjectStatistics {
    char pad0[0x38];
    s32 primaryReactionCount;
    s32 secondaryReactionCount;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_RENDER_PLAYERAI_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_RENDER_PLAYERAI_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
