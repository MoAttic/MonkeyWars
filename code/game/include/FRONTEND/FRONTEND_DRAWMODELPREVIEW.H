#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#define FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#include "COMMON/LABEL.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "ui/portrait_frame.h"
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
    bool measured;       /* the shape below is the one of the model that is loaded */
    PortraitShape shape; /* what the framing of its bay needs to know of the bust */
} ModelPreview;
extern void *Preview_InitModelPreview(ModelPreview *, s32, s32, s32, s32, CVector3, CVector3, f32, s32);
extern void Preview_DrawModelPreview(ModelPreview *self);
/**
 * Poses a preview and hands it to a drawer in place of its own, through no view.
 * @param self The preview.
 * @param drawer The drawer.
 */
extern void Preview_DrawThrough(ModelPreview *self, ActorDrawCallback *drawer);
/**
 * Measures the bust of a preview once, in the pose it stands in. A new model is measured again.
 * @param self The preview.
 * @param axis The line across the picture of the menu camera the cartridge puts the faces of this bay on, in picture heights.
 * @param panel The width of the cartridge's panel there, in picture heights.
 * @return True when the preview holds its shape, false while its model is not there.
 */
extern bool Preview_Measure(ModelPreview *self, f32 axis, f32 panel);
/**
 * Finds the head of a measured preview in the pose and at the angle it has now.
 * @param self The preview, which holds its shape.
 * @param middle Receives the middle of its head across the picture of the menu camera, in picture heights.
 * @return True when middle holds it, false while its model is not there.
 */
extern bool Preview_FollowHead(ModelPreview *self, f32 *middle);
extern void Preview_SetPreviewTransformUpdate(ModelPreview *preview, s32 value);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
