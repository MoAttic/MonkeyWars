#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJ_H
#define COMMON_OBJ_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
extern float k_turretInitialRange;

extern float k_turretVerticalAimLowerLimit;

struct CTurretIntelligence_t;
typedef struct CTurretIntelligence_t CTurretIntelligence;




extern float k_turretIdentityQuaternionW;


struct Result;
typedef struct Result Result;






extern float k_turretVerticalAimUpperLimit;



struct TurretRiderTargetView;
typedef struct TurretRiderTargetView TurretRiderTargetView;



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
    void *target;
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

extern float k_turretTurnAngleScale;

struct Segment;
typedef struct Segment Segment;

struct Rider;
typedef struct Rider Rider;

extern void Libsn_InstallDebuggerExceptionHooks();
extern int Libgultra_TrwGetSr();
extern void Libgultra_TrwSetSr(int sampleRate);

typedef union NavActor { SharedPlayer player; BarrelTrackActorView input; TrackerAimActorView actor; LevelActor owner; } NavActor;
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
#if defined(__has_include)
#endif
#endif
