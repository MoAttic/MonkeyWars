#include "PORT/PTR_OPS.H"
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
    void *actor;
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
    void *actor;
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
    void *leaf;
#line 70
};
struct Middle;
struct NestedPlayerMenuFlagContext;
struct NestedPlayerMenuFlagContext {
    char pad[0x1C];
    void *middle;
#line 76
};

struct PlayerStateDirtyOwnerView;
typedef struct PlayerStateDirtyOwnerView PlayerStateDirtyOwnerView;

struct ControllerPakMenuActorView;
struct PlayerMenuFlagContext;
struct PlayerMenuFlagContext {
    char pad[0xC];
    void *actor;
#line 86
    char pad10[0xC];
    void *parent;
#line 88
};


struct PlayerMenuResumeActor;
struct PlayerMenuResumeActor {
    char pad[0x5D0];
    int waiting;
    char pad5D4[4];
    void *info;
#line 97
};
struct PlayerMenuResumeActor;
struct PlayerMenuResumeContext;
struct PlayerMenuResumeContext {
    char pad[0x1C];
    void *actor;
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



#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
