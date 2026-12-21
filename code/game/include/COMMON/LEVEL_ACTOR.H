#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LEVEL_ACTOR_H
#define COMMON_LEVEL_ACTOR_H
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/ROUTE_CURSOR.H"
#include <stddef.h>
#include "COMMON/ANIMATION_TRACK.H"
struct Dest {
    u32 flags;
    s32 health; /* 0x04 */
    s32 maxHealth; /* 0x08 */
    s32 handle; /* 0x0C */
    s8 level; /* 0x10 */
    u8 pad11;
    u8 state12, state13;
    s8 state14[4];
    f32 initialScale; /* +0x18 */
    s32 reserved1C[4];
    void *table;
#line 3627
    void *entry;
#line 3628
    s8 state;
    s8 old_state;
    s8 requestedState; /* 0x36 */
    char pad37;
    u32 old_entry_flags;
    u32 entry_flags;
    s32 stateTimer; /* 0x40 */
    s32 reserved44;
    CVector3 initialPosition; /* +0x48 */
    CVector3 previousPosition; /* +0x54 */
    f32 initialHeight; /* +0x60 */
    f32 cueTimer; /* 0x64 */
    void *animation;
#line 3641
    s32 animationCount[3];
    s32 reserved78[5];
    f32 height8C;
    f32 height90;
    u8 state94, state95;
    s16 state96;
    u8 reserved98[4];
    f32 height9C;
    CVector3 positionA0;
    void *surfaceAC;
#line 3651
    CVector3 positionB0;
    void *surfaceBC;
#line 3653
    f32 scale;
    f32 entry_scale;
    s16 result;
    s8 state_result;
    u8 count;
    s8 secondaryLevel; /* 0xCC */
    u8 padCD[3];
    s32 reservedD0, reservedWordBeforeTail;
    u8 reservedD8[0x24];
    void *sound;
#line 3663
    u8 pending; /* 0x100 */
    u8 pad101;
    s16 channel; /* 0x102 */
    u8 pad104[4];
    void *enter;
#line 3668
    void *draw;
#line 3669
    void *hit;
#line 3670
    u8 pad114[4];
    void *updateStatus;
    void *callback11C;
#line 3672
    void *updateAngle;
    union { s32 definitionHealth, actionTimer; };
    union { f32 charge; s32 actionDuration; }; /* 0x128 */
    f32 initialCharge;
    s32 reserved130;
    f32 restPitch; /* 0x134 */
    s32 fireCounter, fireMode;
    u8 pad140[4];
    s32 fireEnabled, reserved148, reserved14C, reserved150;
    u8 reserved154[0x1C];
};

typedef struct LevelActor LevelActor;
struct LevelActor {
    u8 kind;
    s8 team;
    char pad2;
    s8 renderPass;
    s16 modelIndex;
    u16 pad6;
    CVector3 position0;
    void *model;
    void *definition;
#line 19
    CVector3 position1;
    CVector3 motionAngles; /* 0x28 */
    void *attached;
#line 22
    s32 motionState; /* 0x38 */
    s32 motionIndex; /* 0x3C */
    f32 floorHeight; /* 0x40 */
    CVector3 floorDirection; /* 0x44 */
    CVector3 scale; /* 0x50 */
    CQuatern rotation;
    f32 yaw; /* 0x6C */
    f32 eyeHeight; /* 0x70 */
    f32 transform[16]; /* 0x74 */
    void *animationMatrices;
#line 32
    void *alternateAnimationMatrices;
    void *shadow;
#line 34
    s16 blendFrames;
    u16 reservedFrame;
    s32 resource; /* 0xC4 */
    s32 resourceKey; /* 0xC8 */
    s32 animationKey; /* 0xCC */
    s32 resourceFlags; /* 0xD0 */
    s32 resourceAlignment; /* 0xD4 */
    s32 resourceHandle; /* 0xD8 */
    s32 resourceState; /* 0xDC */
    s32 resourceWindow; /* 0xE0 */
    u16 type; /* 0xE4 */
    u8 stateE6;
    u8 stateE7;
    Box bounds; /* 0xE8: world-space box the visibility scan tests */
    s32 flags; /* 0x100 */
    f32 blendTime;
    union {
        struct Anim currentTrack;
        struct {
            f32 animationTime;
            s16 animation, nextAnimation;
            u16 frameCount;
            s8 animationPending, animationChanged;
        };
    };
    union {
        struct Anim previousTrack;
        struct {
            s32 animationReference;
            u8 previousState[7];
            u8 stateChanged;
        };
    };
    u8 state138;
    u8 state139;
    u8 shadowAlpha; /* 0x13A */
    u8 state13B;
    f32 blend;
    Shared_ParticleLighting lighting[2]; /* 0x140 */
    union {
        struct Dest behavior;
        struct {
            s32 behaviorFlags; /* 0x170 */
            s32 active; /* 0x174 */
            u8 pad178[4];
            s32 mask;
            u8 pad180[offsetof(struct Dest, entry) - 0x10];
            void *collisionEnabled; /* 0x1A0 */
            u8 pad1A4;
            s8 animationState; /* 0x1A5 */
            u8 pad1A6[0xA];
            f32 motionThreshold; /* 0x1B0 */
            u8 pad1B4[4];
            CVector3 aimPosition; /* 0x1B8 */
            CVector3 referencePosition; /* 0x1C4: reset alongside position0 for menu rendering */
            u8 pad1D0[8];
            void *controller;
        #line 78
            u8 pad1DC[0x28];
            struct RouteCursorState routeCursor; /* 0x204: Playerai_InitializeRouteCursor */
            u8 pad20A[offsetof(struct Dest, state_result) - offsetof(struct Dest, state94) - sizeof(struct RouteCursorState)];
            s8 lean; /* 0x23A */
            u8 updateCount; /* 0x23B */
            s32 actionReady; /* 0x23C */
            u8 pad240[offsetof(struct Dest, pending) - offsetof(struct Dest, secondaryLevel) - sizeof(s32)];
            u8 effectMode; /* 0x270 */
        };
        struct {
            u8 padLock[offsetof(struct Dest, reserved78) + 0x0C];
            void *lockOn;
        };
        struct {
            u8 beforeDraw[offsetof(struct Dest, draw)];
            void *update;
            u8 beforeTransform[offsetof(struct Dest, callback11C) - offsetof(struct Dest, draw) - sizeof(void *)];
            void *controllerUpdate;
            void *updateAngle;
            f32 pitch;
            u8 pad298[0xC];
            f32 restPitch;
            u8 pad2A8[4];
            s32 gear;
        };
    };
    s32 renderFlags; /* 0x2E0 */
    s32 flags2E4;
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
