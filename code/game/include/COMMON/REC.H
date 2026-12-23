#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_REC_H
#define COMMON_REC_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"





union TriggeredPathActorPositionWords;
union TriggeredPathActorPositionWords {
    u8 v0;
    f32 v1;
};

struct Dest;

struct Trigger;

struct MovingPlatformMotionStateView;




struct PathMotionActorView;
typedef struct PathMotionActorView PathMotionActorView;


extern float k_deviceInitialCharge;


struct LevelActor;

struct PathMotionInterpolationState;





struct Settings;
typedef struct Settings Settings;

union TriggeredPathActorPositionWords;
typedef union TriggeredPathActorPositionWords TriggeredPathActorPositionWords;

struct PathMotionActorView;





struct MovingPlatformActorView;
typedef struct MovingPlatformActorView MovingPlatformActorView;


struct MovingActorGameFlagView;
typedef struct MovingActorGameFlagView MovingActorGameFlagView;








struct PathMotionWaypoint;
typedef struct PathMotionWaypoint PathMotionWaypoint;



struct MovingPlatformActorView;


struct PathMotionWaypoint;



struct MovingPlatformMotionStateView;
typedef struct MovingPlatformMotionStateView MovingPlatformMotionStateView;




struct PathMotionInterpolationState;
typedef struct PathMotionInterpolationState PathMotionInterpolationState;


struct MovingActorGameFlagView;


struct TriggeredMotionSoundOption;

typedef struct ActorMotionDefinition {
    s32 flags; /* 0x0 */
    u16 radial; /* 0x4 */
    u8 pad6[2];
    u8 pad8[4];
    s32 eventMask; /* 0xC */
    s32 secondaryEventMask; /* 0x10 */
    u8 pad14[2];
    s16 soundEnabled; /* 0x16 */
    s16 soundIndex; /* 0x18 */
    u8 pad1A[0xA];
    s32 transitionFlags; /* 0x24 */
    u8 pad28[0x4];
    f32 height; /* 0x2C */
    f32 radius; /* 0x30 */
    f32 heading; /* 0x34 */
    f32 transitionTime; /* 0x38 */
    u8 pad3C[0x4];
    f32 speed; /* 0x40 */
    u8 pad44[0x4];
    f32 progressScale; /* 0x48 */
    f32 openThreshold; /* 0x4C */
    f32 closeThreshold; /* 0x50 */
    u8 pad54[0x18];
    f32 eventThreshold; /* 0x6C */
} ActorMotionDefinition;
/* The motion block of the actor motion pack record below: 0x70 bytes. */
_Static_assert(sizeof(ActorMotionDefinition) == 0x70, "pack record");
typedef struct ActorMotionResource {
    s32 kind; /* 0x0 */
    u8 pad4[0x10];
    ActorMotionDefinition motion; /* 0x14 */
} ActorMotionResource;
_Static_assert(sizeof(ActorMotionResource) == 132, "pack record");
#if defined(__has_include)
#endif
#endif
