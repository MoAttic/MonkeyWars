#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LEVEL_ACTOR_H
#define COMMON_LEVEL_ACTOR_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/ROUTE_CURSOR.H"
#include "COMMON/ANIMATION_TRACK.H"

typedef struct CQuatern_t CQuatern;
struct CQuatern_t {
    float x;
    float y;
    float z;
    float w;
};

/* The behavior record of a level actor. Each actor kind gives the record its own meaning: a weapon keeps its fire
 * state here, a turret its aim, a device its cue and route. One field per meaning. */
struct Dest {
    u32 flags;
    s32 health;
    s32 maxHealth;
    s32 handle; /* mask of the body parts drawn and hit */
    s8 level;
    u8 state12, state13;
    s8 state14[4];
    f32 initialScale;
    const struct ActorStateTable *table;
    const struct StateEntry *entry;
    s8 state;
    s8 old_state;
    s8 requestedState;
    u32 old_entry_flags;
    u32 entry_flags;
    f32 stateTimer;
    CVector3 initialPosition;
    CVector3 previousPosition;
    f32 initialHeight;
    f32 cueTimer;
    void *animation;
    CVector3 goalOffset; /* trackers: offset from the goal they steer to */
    void *lockOn;
    void *previousModel;
    f32 height8C;
    f32 height90;
    struct RouteCursorState routeCursor;
    f32 height9C;
    CVector3 positionA0;
    void *surfaceAC;
    CVector3 positionB0;
    void *surfaceBC;
    f32 scale;
    f32 entry_scale;
    s16 result;
    s8 state_result;
    u8 busy;
    s8 secondaryLevel;
    s32 actionReady;
    CVector3 muzzle;
    u32 sound; /* voice handle of the loop playing now, 0 for none */
    u8 pending;
    s16 channel;
    ActorStateCallback *enter;
    ActorDrawCallback *draw;
    ActorHitCallback *hit;
    ActorContactCallback *updateStatus;
    ActorStateCallback *callback11C; /* builds the transform */
    ActorPoseCallback *updateAngle;
    s32 fireSequence;
    s32 actionTimer;
    f32 pitch;
    s32 actionDuration;
    f32 charge;
    f32 initialCharge;
    f32 chargeReserve;
    f32 restPitch;
    s32 fireCounter;
    s32 fireMode;
    s32 fireEnabled;
    f32 chargeLevel;
    s32 triggered;
    s32 alternate;
    s32 openTimer;
    CVector3 twistAxis; /* axis of the impact twist applied to the bones of a hit actor */
    s8 motionPhase; /* platform phase or turret move direction; nonzero also stops retargeting */
    s8 kind1Slot; /* slot among the kind 1 actors of the level */
    f32 motionTimer; /* platform segment timer */
    void *lockedTarget;
    f32 targetTimer;
    f32 wavePhase; /* platform bob phase */
    void *anchorTarget; /* the object a tracker or turret rider is anchored to */
    void *combatTarget;
    CVector3 attachmentPosition;
    CVector3 attachmentDirection;
    f32 triggerTime;
    CVector3 platformShake;
    CVector3 tilt; /* turret aim and plane angles; y and z are the path secondary and tertiary angles */
    f32 pendingSeconds; /* time into the next count of the wait in pending */
    f32 sendSeconds; /* time into the period between two sends of the attachment effects */
    u32 sendBuild; /* the built frame that last advanced sendSeconds */
    u8 sendDue; /* that frame sends */
    f32 twistSeconds; /* time into the next count of the impact twist in state12 */
};

typedef struct LevelActor LevelActor;
struct LevelActor {
    u8 kind;
    s8 team;
    s8 modelVariant;
    s8 renderPass;
    s16 modelIndex;
    CVector3 position0;
    void *model;
    void *definition;
    CVector3 position1;
    CVector3 motionAngles;
    void *attached;
    s32 motionState;
    s32 motionIndex;
    f32 floorHeight;
    CVector3 floorDirection;
    CVector3 scale;
    CQuatern rotation;
    f32 yaw;
    f32 eyeHeight;
    f32 transform[16];
    void *animationMatrices;
    void *alternateAnimationMatrices;
    void *shadow;
    s16 blendFrames;
    s32 resource;
    s32 resourceKey;
    s32 animationKey;
    s32 resourceFlags;
    s32 resourceAlignment;
    s32 resourceHandle;
    s32 resourceState;
    s32 resourceWindow;
    u16 type;
    u8 stateE6;
    u8 stateE7;
    Box bounds;
    s32 flags;
    struct Anim currentTrack;
    struct Anim previousTrack;
    f32 blendTime;
    u8 state138;
    u8 state139;
    u8 shadowAlpha;
    u8 state13B;
    f32 blend;
    Shared_ParticleLighting lighting[2];
    struct Dest behavior;
    s32 renderFlags; /* the attachments that are on */
    s32 lightSerial; /* cache serial of the actor's light */
    u32 litModel; /* model key the serial stands for, 0 before the first draw */
    u8 colorFrame; /* game frame counter of the last color update */
    s32 frameValue;
    f32 effectOffsetBase; /* effect actors: base of the spawn offset */
    f32 effectOffsetScale; /* effect actors: scale of the spawn offset */
    f32 initialSecondaryAngle; /* path actors: the angles and speeds the interpolation starts from */
    f32 initialHeading;
    f32 initialTertiaryAngle;
    f32 movementSpeed;
    f32 pauseRemaining;
    CVector3 previousDirection; /* path actors: direction blended from */
    f32 directionBlend;
    CVector3 pathDirection;
};
#if defined(__i386__)
#include <stddef.h>
_Static_assert(offsetof(LevelActor, definition) == 0x18, "level actor layout");
_Static_assert(offsetof(LevelActor, resourceWindow) == 0xE0, "level actor layout");
_Static_assert(offsetof(LevelActor, flags) == 0x100, "level actor layout");
_Static_assert(offsetof(LevelActor, behavior) == 0x168, "level actor layout");
_Static_assert(offsetof(struct Dest, health) == 4, "level actor behavior layout");
_Static_assert(offsetof(struct Dest, twistAxis) == 0x11C, "level actor behavior layout");
#endif
/* SharedPlayer embeds two LevelActor records, so its header follows the complete type. */
#include "COMMON/VECTOR4F.H"
#endif
