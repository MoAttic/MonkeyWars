#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_MOTION_STEP_H
#define COMMON_MOTION_STEP_H
#include "TYPES.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
/* Contact positions and interpolation outputs used by the movement solver. */
/* Contact result beginning at ActorMotion.collisionState; also passed separately
 * by the actor collision resolver to the contact flag helpers. */
typedef struct MotionContactResult {
    s32 state;
    f32 damping;
    s32 mode;
    s32 material;
    s32 flags;
} MotionContactResult;
/* The one frame of an actor move: the sweep input, the nearest contact found so far and the ground probe. */
typedef struct ActorMotion {
    LevelActor *actor; /* the actor being moved: a SharedPlayer passes its body actor */
    s32 actorFlags;
    f32 sweepExtentFirst;
    f32 radius;
    f32 height;
    f32 bottom;
    f32 sweepExtentLast;
    f32 heightMargin;
    s32 candidate;
    s32 grounded;
    s32 candidateIndex;
    s32 orientationActive;
    s32 horizontalTicks;
    s32 verticalTicks;
    s32 transitionActive;
    u32 flags;
    CCollisionInfo2_t *motionSettings;
    CVector3 start;
    CVector3 end;
    CVector3 velocity;
    CVector3 direction;
    CVector3 orientation;
    f32 distance;
    CVector3 boundsMin;
    CVector3 boundsMax;
    f32 horizontalBounds[4];
    u16 *floorPolygon;
    s32 collisionState;
    f32 damping;
    s32 mode;
    s32 contactAuxValue;
    s32 contactValue;
    s32 contactCount;
    CVector3 contacts[4];
    CVector3 normal;
    LevelActor *hitActor;
    s32 blockValue;
    Block70 block10C;
    f32 blend;
    CVector3 interpolated;
    CVector3 contactNormal;
    CVector3 position;
    CVector3 projectedOrientation;
    s32 segmentProjection;
    f32 groundProbeX;
    f32 groundProbeY;
    f32 groundProbeZ;
    f32 previousContactX;
    s32 previousContactBits;
    f32 previousContactZ;
    u32 probeFlags;
    s32 probeWord1;
    s32 probeWord2;
    s32 probeWord3;
    s32 probeWord4;
    s32 probeWord5;
    s32 probeWord6;
    f32 heading;
} ActorMotion;
#if defined(__has_include)
#endif
#endif
