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




struct Rec;
typedef struct Rec Rec;


struct PathMotionActorView;
typedef struct PathMotionActorView PathMotionActorView;


extern float k_deviceInitialCharge;


struct ActorMotionState;
struct LevelActor;

struct PathMotionInterpolationState;


struct Rec;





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




struct CPlatformIntelligence;
struct CPlatformIntelligence {
    char pad0[4];
    u16 moving;
    char pad6[0x1E];
    u32 flags;
    u8 bobMode;
    u8 linear;
    u8 yawMode;
    char pad2B;
    f32 rise;
    f32 radius;
    f32 angle;
    char pad38[4];
    f32 yaw;
    char pad40[4];
    f32 bob;
    char pad48[0xC];
    f32 triggerDelay;
    f32 displacement;
    f32 duration;
};



struct CPlatformIntelligence;
typedef struct CPlatformIntelligence CPlatformIntelligence;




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
typedef struct ActorMotionResource {
    s32 kind; /* 0x0 */
    u8 pad4[0x10];
    ActorMotionDefinition motion; /* 0x14 */
} ActorMotionResource;
typedef struct ActorMotionHooks { void *reserved[2]; void *onStep; u8 padC[0x10]; s32 flags; } ActorMotionHooks;
#line 166
/* The motion record of a device actor. It is the behavior record of the actor, struct Dest, seen under the names the
   device code reads: every member sits at the place the same member of struct Dest has. */
typedef struct ActorMotionState {
    s32 flags;
    s32 health;
    s32 maxHealth;
    s32 handle;
    s8 level;
    u8 state12, state13;
    s8 state14[4];
    f32 initialScale;
    void *table;
    void *hooks;
    s8 mode;
    s8 action;
    s8 state;
    u32 old_entry_flags;
    u32 entry_flags;
    f32 timer;
    f32 motionThreshold;
    CVector3 position;
    CVector3 previousPosition;
    f32 height;
    f32 speed;
    void *target;
    s32 animationCount[3];
    void *lockOn;
    f32 height8C;
    f32 height90;
    s8 routeMode;
    u8 route;
    u16 start;
    u16 destination;
    f32 height9C;
    CVector3 base;
    void *surfaceAC;
    CVector3 positionB0;
    void *surfaceBC;
    f32 scale;
    f32 entry_scale;
    s16 result;
    s8 state_result;
    s8 actionPending;
    s8 secondaryLevel;
    s32 actionReady;
    CVector3 muzzle;
    void *sound;
    u8 pending;
    s16 channel;
    void *update;
    void *secondaryUpdate;
    void *event;
    void *updateStatus;
    void *transform;
    void *updateAngle;
    s32 fireSequence;
    s32 animation;
    s32 remainingCount;
    s32 reservedWord12C;
    s32 reservedWord130;
    f32 initialCharge;
    f32 chargeReserve;
    f32 yaw;
    f32 pitch;
    f32 progress;
    s32 reservedWord144;
    s32 reservedWord148;
    s32 reservedWord14C;
    s32 reservedWord150;
    s32 reservedWord168;
    s32 openTimer;
} ActorMotionState;
#if defined(__has_include)
#endif
#endif
