#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#define FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#include "COMMON/LABEL.H"
#include "COMMON/LEVEL_ACTOR.H"
struct ModelPreview;
extern void Preview_SelectPreviewModel(struct ModelPreview *preview, s32 id, s32 extra, s32 expected);
extern void Preview_SelectMatchingPreviewModel(struct ModelPreview *preview, s32 id, s32 extra, s32 expected);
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
    LevelActor sub190;
    s32 modelLoaded;
    CVector3 position;
    CVector3 facing;
    f32 angleDegrees;
    s32 updatePose;
    s32 pitchDegrees;
    f32 pullScale;  /* how far the bay's camera is pulled back from the model, see motech_viewport_embed_pull_back */
    f32 pullAnchor; /* the height of the bay the pull keeps still, in bay heights */
} ModelPreview;
extern void *Preview_InitModelPreview(ModelPreview *, s32, s32, s32, s32, CVector3, CVector3, f32, s32);
extern void Preview_DrawModelPreview(ModelPreview *self);
extern void Preview_SetPreviewTransformUpdate(ModelPreview *preview, s32 value);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
