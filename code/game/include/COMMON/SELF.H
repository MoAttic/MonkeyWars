#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_SELF_H
#define COMMON_SELF_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/NAVIGATION_NODE_AND_ROUTE_VIEWS.H"
extern float g_wheelNegativeAngleWrap;



struct Self;
struct BrainNavUpdateVisiblePursuit;
struct Self {
    char pad0[8];
    CVector3 pos;
    char pad14[0x24];
    s32 flags;
    char pad3C[0x30];
    f32 yaw;
    char pad70[0x168];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr self;
#else
#line 20
    struct Self *self;
#endif
#line 21
    char pad1DC[0x3F8];
    s32 slot;
    char pad5D8[0xCC];
    f32 strafe;
    char pad6A8[0xDAC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr brain;
#else
#line 26
    struct BrainNavUpdateVisiblePursuit *brain;
#endif
#line 27
};

struct BrainNavUpdateVisiblePursuit {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 30
    struct Self *player;
#endif
#line 31
    s32 route;
    char pad8[8];
    s32 node;
    s32 routeNodes[4]; /* 0x14 */
    char pad24[0x40];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 36
    struct Self *target;
#endif
#line 37
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr routeObject;
#else
#line 37
    struct Player *routeObject; /* 0x68 */
#endif
#line 38
    char pad6C[0x50];
    s32 routeState; /* 0xBC */
    char padC0[0x130];
    f32 clearance[8]; /* 0x1F0 */
    char pad210[0x20];
    s32 combat;
    char pad234[0xA4];
    s32 timer;
    s32 pattern;
    char pad2E0[0x38];
    s32 frames;
    s32 visible;
};


struct CloseAttackActor;


struct CloseAttackBrain;
typedef struct CloseAttackBrain CloseAttackBrain;


extern float g_wheelMinimumSectorAngle;

struct CloseAttackActor;
typedef struct CloseAttackActor CloseAttackActor;

struct CloseAttackActor;
struct CloseAttackBrain;
struct CloseAttackActor {
    char pad0[8];
    CVector3 pos;
    char pad14[0x24];
    s32 flags;
    char pad3C[0x30];
    f32 yaw;
    char pad70[0x168];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr self;
#else
#line 75
    struct CloseAttackActor *self;
#endif
#line 76
    char pad1DC[0x3F8];
    s32 slot;
    char pad5D8[0xCC];
    f32 strafe;
    f32 forward;
    s32 w6AC;
    s32 buttons;
    char pad6B4[0xDA0];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr brain;
#else
#line 84
    struct CloseAttackBrain *brain;
#endif
#line 85
};

struct CloseAttackBrain {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr player;
#else
#line 88
    CloseAttackActor *player;
#endif
#line 89
    s32 route;
    s32 w8;
    s32 destination;
    s32 node;
    s32 routeNodes[4]; /* 0x14 */
    char pad24[0x40];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 95
    CloseAttackActor *target;
#endif
#line 96
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr routeObject;
#else
#line 96
    struct Player *routeObject; /* 0x68 */
#endif
#line 97
    char pad6C[0x50];
    s32 routeState; /* 0xBC */
    char padC0[0x130];
    f32 clearance[8]; /* 0x1F0 */
    char pad210[0x10];
    s32 state; /* 0x220 */
    char pad224[0xC];
    s32 combat;
    char pad234[0xA4];
    s32 timer;
    s32 pattern;
    s32 distance;
    char pad2E4[0x18];
    s32 reset2FC; /* 0x2FC: reset after route initialization */
    char pad300[0x18];
    s32 frames;
    s32 visible;
    s32 fireTimer;
};


struct BrainNavUpdateVisiblePursuit;
typedef struct BrainNavUpdateVisiblePursuit BrainNavUpdateVisiblePursuit;




struct WheelProbeState;
struct WheelProbeState {
    s32 active;
    char pad4[0x1CC - 4];
    s32 timer;
    f32 first[8];
    f32 second[8];
    f32 level;
    char pad214[0x288 - 0x214];
    s32 ready;
};

struct SweepHit;
struct SweepHit {
    char pad0[0xE4];
    CVector3 pos;
    char padF0[0xC];
    s32 kind;
};


struct WheelProbeClipState;
struct WheelProbeClipState {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr clip;
#else
#line 147
    void *clip;
#endif
#line 148
    char pad4[0x1C8];
    int frame;
};

struct WheelProbeClipState;
typedef struct WheelProbeClipState WheelProbeClipState;



extern float g_wheelSectorConversionLimits[2];


extern float g_wheelPositiveAngleWrap;

extern float g_wheelMaximumSectorAngle;


struct Shared_Actor;







struct SweepHit;
typedef struct SweepHit SweepHit;




extern float g_wheelAngleToSectorScale;


struct Self;
typedef struct Self Self;


extern float g_wheelSectorAngleOffset;

struct LevelActor;







extern float g_behaviorInitialPlayerLevel;

extern float g_behaviorInitialPlayerDistance;






extern s32 Graphu64_NextRandom(void);

extern s32 Portal_CollectIncidentLinks(NavigationLinkListView *, s32, s32 *, s32 *);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_SELF_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_SELF_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
