#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#define FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#include "COMMON/LABEL.H"
extern void Preview_SetPreviewFacing(PreviewFacingView *preview, CVector3 v);
struct ModelPreview;
extern void Preview_SelectPreviewModel(struct ModelPreview *preview, s32 id, s32 extra, s32 expected);
extern void Preview_SelectMatchingPreviewModel(struct ModelPreview *preview, s32 id, s32 extra, s32 expected);
extern void Preview_SetPreviewAngle(PreviewAngleView *preview, s32 angle);
extern void Preview_SetPreviewPosition(PreviewPositionView *preview, CVector3 v);
typedef struct PreviewActorDefinition {
    s32 kind;
    s32 gate;
    f32 presetFloat;
    s32 characterWord;
    char pad10[0x14 - 0x10];
    s32 flags;
    s32 boundsA;
    s32 boundsB;
    char pad20[0x180 - 0x20];
    s32 reservedWordLow;
    s32 reservedWord;
} PreviewActorDefinition;
typedef struct ModelPreviewActor {
    u8 kind;
    s8 team;
    s8 reserved2;
    s8 actorStateByte;
    u16 modelIndex; /* 0x4: LevelActor modelIndex */
    char pad6[0x8 - 0x6];
    CVector3 position;
    s32 modelRecord;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr definition;
#else
#line 32
    void *definition;
#endif
#line 33
    s32 velocityXBits;
    s32 velocityYBits;
    s32 velocityZBits;
    s32 motionAngleXBits;
    s32 motionAngleYBits;
    s32 motionAngleZBits;
    s32 attachedObjectAddress;
    s32 motionState;
    s32 motionIndex;
    f32 floorHeight;
    s32 floorDirectionXBits;
    f32 floorDirectionY;
    s32 floorDirectionZBits;
    CVector3 scale;
    s32 rotationXBits;
    s32 rotationYBits;
    s32 rotationZBits;
    s32 rotationWBits;
    f32 yaw;
    s32 eyeHeightBits;
    Matrix transform;
    s32 animationMatrixBufferAddress;
    s32 previousAnimationMatrixBufferAddress;
    s32 shadowAddress;
    char padC0[0xC4 - 0xC0];
    s32 resource;
    s32 resourceKey;
    s32 animationKey;
    s32 resourceFlags;
    s32 resourceAlignment;
    s32 resourceHandle;
    s32 resourceState;
    s32 resourceWindow;
    u16 type; /* 0xE4: LevelActor type */
    s8 actorStateE6;
    s8 actorStateE7;
    char padE8[0x100 - 0xE8];
    s32 flags;
    f32 animationTime;
    s16 animation;
    s16 nextAnimation;
    char pad10C[0x10E - 0x10C];
    s8 animationPending;
    s8 animationChanged;
    char pad110[0x138 - 0x110];
    s8 actorState138;
    s8 actorState139;
    char pad13A[0x13B - 0x13A];
    s8 actorState13B;
    char pad13C[0x140 - 0x13C];
    Box lightingZero;
    Box lightingOne;
    char pad170[0x1A0 - 0x170];
    s32 collisionEnabled;
    char pad1A4[0x1A5 - 0x1A4];
    s8 animationState;
    char pad1A6[0x1C4 - 0x1A6];
    CVector3 referencePosition;
    char pad1D0[0x1D8 - 0x1D0];
    s32 controllerAddress;
    char pad1DC[0x23A - 0x1DC];
    s8 lean;
    u8 updateCount;
    char pad23C[0x27C - 0x23C];
    s32 actorUpdateAddress;
    char pad280[0x28C - 0x280];
    s32 controllerUpdateAddress;
    char pad290[0x2E0 - 0x290];
    s32 renderFlags;
    s32 reservedWord1;
} ModelPreviewActor;
typedef struct ModelPreview {
    s32 actorKind;
    PreviewActorDefinition copy4;
    char pad18C[0x190 - 0x18C];
    ModelPreviewActor sub190;
    s32 modelLoaded;
    char pad47C[0x480 - 0x47C];
    CVector3 position;
    CVector3 facing;
    f32 angleDegrees;
    s32 updatePose;
    s32 pitchDegrees;
} ModelPreview;
extern void *Preview_InitModelPreview(ModelPreview *, s32, s32, s32, s32, CVector3, CVector3, f32, s32);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_FRONTEND_DRAWMODELPREVIEW_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_FRONTEND_FRONTEND_DRAWMODELPREVIEW_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
