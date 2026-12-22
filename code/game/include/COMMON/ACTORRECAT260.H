#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ACTORRECAT260_H
#define COMMON_ACTORRECAT260_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/TEXTLAYERMETRICS.H"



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
struct NestedPlayerMenuFlagContext;
struct NestedPlayerMenuFlagContext {
    char pad[0x1C];
    void *middle;
#line 76
};


struct PlayerMenuFlagContext;
struct PlayerMenuFlagContext {
    char pad[0xC];
    void *actor;
#line 86
    char pad10[0xC];
    void *parent;
#line 88
};


struct PlayerMenuResumeContext;
struct PlayerMenuResumeContext {
    char pad[0x1C];
    void *actor;
#line 103
};

struct PlayerMenuResumeContext;
typedef struct PlayerMenuResumeContext PlayerMenuResumeContext;


struct MenuPromptKindView;




struct NestedPlayerMenuFlagContext;


struct PlayerRespawnMenuContext;
typedef struct PlayerRespawnMenuContext PlayerRespawnMenuContext;



struct MenuRules;
#if defined(VERSION_DE) || defined(VERSION_US) || defined(VERSION_US_REV1)
s32 Player_FormatPlayerResultScore(struct LayeredText *field, struct MenuRules *holder);
#endif



#if defined(__has_include)
#endif
#endif
