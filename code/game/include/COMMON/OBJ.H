#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_OBJ_H
#define COMMON_OBJ_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
struct Obj;
typedef struct Obj Obj;


struct TurretSetupState;
struct TurretSetupState {
    char pad0[0x2C];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr table;
#else
#line 16
    void *table;
#endif
#line 17
    char pad30[7];
    s8 state; /* 0x37 */
    char pad38[0x64 - 0x38];
    f32 threshold; /* 0x64 */
    char pad68[0x108 - 0x68];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr first;
#else
#line 22
    void *first;
#endif
#line 23
    s32 pad10C;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr second;
#else
#line 24
    void *second;
#endif
#line 25
    char pad114[0x11C - 0x114];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr third;
#else
#line 26
    void *third;
#endif
#line 27
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr fourth;
#else
#line 27
    void *fourth;
#endif
#line 28
    f32 speed;
    s32 pad128;
    s32 rate;
    s32 a;
    f32 range;
    s32 b;
    s32 c;
};

extern float k_turretInitialRange;

extern float k_turretVerticalAimLowerLimit;

struct CTurretIntelligence_t;
typedef struct CTurretIntelligence_t CTurretIntelligence;




extern float k_turretIdentityQuaternionW;


struct Result;
typedef struct Result Result;






extern float k_turretVerticalAimUpperLimit;

struct TurretPlayerRelation;
typedef struct TurretPlayerRelation TurretPlayerRelation;

struct Hook;
struct Obj;
struct Obj {
    char pad0[0x30];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr hook;
#else
#line 67
    struct Hook *hook;
#endif
#line 68
    char pad34[0x12C - 0x34];
    int count;
    char pad130[0x13C - 0x130];
    float timer;
};

struct TurretRiderTargetView;
typedef struct TurretRiderTargetView TurretRiderTargetView;

struct TurretPlayerRelation;
struct TurretPlayerRelation {
    char pad[0x1D8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr linked;
#else
#line 80
    struct TurretPlayerRelation *linked;
#endif
#line 81
    char pad1DC[0x5D8 - 0x1DC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr info;
#else
#line 82
    Record *info;
#endif
#line 83
    char pad5DC[0x5E4 - 0x5DC];
    int active;
};


struct Segment;
struct Segment {
    char pad0[0x5C];
    f32 rise;
    f32 radius;
    f32 angle;
    f32 length;
};

struct Result;
struct Result {
    char pad0[4];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 100
    SharedPlayer *target;
#endif
#line 101
    char pad8[0x38];
    f32 distance;
};

struct CTurretIntelligence_t;
struct CTurretIntelligence_t {
    char pad0[0x3C];
    s32 m_GunNode; /* 0x3C: rotation event selector */
    s32 m_RotNode;
    f32 rate;
    f32 limit;
    f32 m_SightRadius;
    s32 pad50;
    f32 range;
    f32 m_FireAngle;
    char pad5C[0x70-0x5C];
    u8 m_TargetVisibleMotionType;
    u8 m_TargetNotVisibleMotionType;
};

struct NavigationTrack {
    u8 prefix[4];
    u32 flags; /* 0x4 */
    u8 pad8[0xC];
    CTurretIntelligence segment;
};


extern float k_turretStateTimeout;

extern f32 g_turretAimSine;

struct TurretAimOwnerView;
struct TurretAimOwnerView {
    char pad0[0x18];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr definition;
#else
#line 136
    char * definition;
#endif
#line 137
#if __SIZEOF_POINTER__ > 4
    char pad18[0x6C - 0x18 - sizeof(N64cGuestPtr)];
#else
#line 137
    char pad18[0x6C - 0x18 - sizeof(char*)];
#endif
#line 138
    f32 heading; /* 0x6C */
    char pad70[0x20C - 0x70];
    f32 targetHeading; /* 0x20C */
    char pad210[0x294 - 0x210];
    f32 pitch;
};

extern float k_turretTurnAngleScale;

struct Segment;
typedef struct Segment Segment;

struct ItemMenuSelectionView;
struct TurretSetupState;

struct TurretAimOwnerView;
typedef struct TurretAimOwnerView TurretAimOwnerView;

struct Rider;
typedef struct Rider Rider;

extern void Libsn_InstallDebuggerExceptionHooks();
extern int Libgultra_TrwGetSr();
extern void Libgultra_TrwSetSr(int sampleRate);

typedef union NavActor { SharedPlayer player; BarrelTrackActorView input; TrackerAimActorView actor; struct Owner owner; } NavActor;
typedef struct NavVec { CVector3 v; f32 fourth; } NavVec;


/* Shared object layout established by rotation consumers. */
struct RotationObject {
    u8 padding000[0x130];
    f32 angleX; /* 0x130 */
    f32 angleY; /* 0x134 */
    f32 angleZ; /* 0x138 */
};


/* Shared object layout established by weapon-events consumers. */
struct WeaponEventSource {
    u8 padding000[0xCB];
    char eventEnabled; /* 0xCB */
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJ_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJ_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
