#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#define FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#include "COMMON/LABEL.H"
#include "COMMON/LEVEL_ACTOR.H"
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
/* The actor definition copy of a model preview (actor definition pack section): 392 bytes. */
_Static_assert(sizeof(PreviewActorDefinition) == 392, "preview actor definition record");
typedef struct ModelPreview {
    s32 actorKind;
    PreviewActorDefinition copy4;
    char pad18C[0x190 - 0x18C];
    LevelActor sub190;
    s32 modelLoaded;
    char pad47C[0x480 - 0x47C];
    CVector3 position;
    CVector3 facing;
    f32 angleDegrees;
    s32 updatePose;
    s32 pitchDegrees;
} ModelPreview;
extern void *Preview_InitModelPreview(ModelPreview *, s32, s32, s32, s32, CVector3, CVector3, f32, s32);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
