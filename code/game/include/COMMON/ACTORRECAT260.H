#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_ACTORRECAT260_H
#define COMMON_ACTORRECAT260_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTLAYERMETRICS.H"

struct ControllerPakMenuActorView;
typedef struct ControllerPakMenuActorView ControllerPakMenuActorView;

struct ControllerPakMenuActorView;
struct ControllerPakMenuActorView {
    char pad[0x58];
    int flags58;
    char pad5c[0xC4];
    int flags120;
    char pad124[0x9C];
    int flags1c0;
    char pad1c4[0x4C];
    int flags210;
    char pad214[0x24];
    int flags238;
    char pad23c[0x24];
    int flags260;
};

struct ControllerPakMenuContext;
struct ControllerPakMenuContext {
    char pad[12];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actor;
#else
#line 30
    ControllerPakMenuActorView *actor;
#endif
#line 31
    char pad2[12];
    int playerAddress;
};


struct ControllerPakMenuContext;
typedef struct ControllerPakMenuContext ControllerPakMenuContext;


struct PlayerRespawnMenuActor;
struct PlayerRespawnMenuActor {
    char pad0[4928];
    s32 respawnDelayFrames;
    char pad1344[268];
    s32 computerControlled;
};

struct PlayerRespawnMenuActor;
struct PlayerRespawnMenuContext;
struct PlayerRespawnMenuContext {
    char pad0[28];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actor;
#else
#line 52
    struct PlayerRespawnMenuActor * actor;
#endif
#line 53
};



struct PlayerMenuFlagContext;
typedef struct PlayerMenuFlagContext PlayerMenuFlagContext;

struct Leaf;
struct Leaf {
    char pad[0x8E];
    u8 flag;
};
struct Leaf;
struct Middle;
struct Middle {
    char pad[0x5D8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr leaf;
#else
#line 69
    struct Leaf *leaf;
#endif
#line 70
};
struct Middle;
struct NestedPlayerMenuFlagContext;
struct NestedPlayerMenuFlagContext {
    char pad[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr middle;
#else
#line 75
    struct Middle *middle;
#endif
#line 76
};

struct PlayerStateDirtyOwnerView;
typedef struct PlayerStateDirtyOwnerView PlayerStateDirtyOwnerView;

struct ControllerPakMenuActorView;
struct PlayerMenuFlagContext;
struct PlayerMenuFlagContext {
    char pad[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actor;
#else
#line 85
    struct ControllerPakMenuActorView *actor;
#endif
#line 86
    char pad10[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr parent;
#else
#line 87
    PlayerStateDirtyOwnerView *parent;
#endif
#line 88
};


struct PlayerMenuResumeActor;
struct PlayerMenuResumeActor {
    char pad[0x5D0];
    int waiting;
    char pad5D4[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr info;
#else
#line 96
    FragTagProfileFlagView *info;
#endif
#line 97
};
struct PlayerMenuResumeActor;
struct PlayerMenuResumeContext;
struct PlayerMenuResumeContext {
    char pad[0x1C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr actor;
#else
#line 102
    struct PlayerMenuResumeActor *actor;
#endif
#line 103
};

struct PlayerMenuResumeContext;
typedef struct PlayerMenuResumeContext PlayerMenuResumeContext;


struct MenuPromptKindView;



struct PlayerRespawnMenuActor;
typedef struct PlayerRespawnMenuActor PlayerRespawnMenuActor;

struct NestedPlayerMenuFlagContext;


struct PlayerRespawnMenuContext;
typedef struct PlayerRespawnMenuContext PlayerRespawnMenuContext;



struct MenuRules;
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
s32 Player_FormatPlayerResultScore(struct LayeredText *field, struct MenuRules *holder);
#endif



/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ACTORRECAT260_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ACTORRECAT260_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
