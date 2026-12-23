#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJ_H
#define COMMON_OBJ_H
#include <stddef.h>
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
    char pad0[4];
    u16 moving; /* +0x04: moving platform active flag */
    char pad6[0x24 - 0x6];
    u32 flags; /* +0x24: moving platform behaviour flags */
    u8 bobMode; /* +0x28 */
    u8 linear; /* +0x29 */
    u8 yawMode; /* +0x2A */
    char pad2B;
    f32 rise; /* +0x2C */
    f32 radius; /* +0x30 */
    f32 angle; /* +0x34 */
    char pad38[4];
    s32 m_GunNode; /* 0x3C: rotation event selector */
    s32 m_RotNode;
    f32 rate;
    f32 limit;
    f32 m_SightRadius;
    s32 pad50;
    f32 range;
    f32 m_FireAngle;
    union {
        f32 segmentRise; /* +0x5C: the turret segment rise */
        f32 duration; /* +0x5C: the moving platform trip time */
    };
    f32 segmentRadius; /* +0x60 */
    f32 segmentAngle; /* +0x64 */
    f32 segmentLength; /* +0x68 */
    char pad6C[0x70 - 0x6C];
    u8 m_TargetVisibleMotionType;
    u8 m_TargetNotVisibleMotionType;
};
/* The embedded segment of the navigation track pack record: 0x72 bytes of members padded to 116. */
_Static_assert(sizeof(struct CTurretIntelligence_t) == 116, "turret record");
#if defined(__i386__)
_Static_assert(offsetof(struct CTurretIntelligence_t, moving) == 0x04, "turret record");
_Static_assert(offsetof(struct CTurretIntelligence_t, flags) == 0x24, "turret record");
_Static_assert(offsetof(struct CTurretIntelligence_t, bobMode) == 0x28, "turret record");
_Static_assert(offsetof(struct CTurretIntelligence_t, rise) == 0x2C, "turret record");
_Static_assert(offsetof(struct CTurretIntelligence_t, angle) == 0x34, "turret record");
_Static_assert(offsetof(struct CTurretIntelligence_t, m_GunNode) == 0x3C, "turret record");
_Static_assert(offsetof(struct CTurretIntelligence_t, segmentRise) == 0x5C, "turret record");
_Static_assert(offsetof(struct CTurretIntelligence_t, segmentLength) == 0x68, "turret record");
_Static_assert(offsetof(struct CTurretIntelligence_t, m_TargetVisibleMotionType) == 0x70, "turret record");
#endif

struct NavigationTrack {
    u8 prefix[4];
    u32 flags; /* 0x4 */
    u8 pad8[0xC];
    CTurretIntelligence segment;
};
_Static_assert(sizeof(struct NavigationTrack) == 136, "pack record");


extern float k_turretStateTimeout;

extern f32 g_turretAimSine;

extern float k_turretTurnAngleScale;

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
