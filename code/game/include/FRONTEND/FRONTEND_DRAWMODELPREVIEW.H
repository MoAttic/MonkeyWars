#include "PORT/PTR_OPS.H"
#line 1
#ifndef FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#define FRONTEND_FRONTEND_DRAWMODELPREVIEW_H
#include "COMMON/LABEL.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/CALLBACK_TYPES.H"
#include "ui/preview_shape.h"
struct ModelPreview;
struct PreviewBay;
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
    s32 pitchDegrees;
    bool measured;       /* the shape below is the one of the model that is loaded */
    bool swarm;          /* the model is a swarm, measured by everything it shows (PreviewShape_MeasureSwarm) */
    PreviewShape shape;  /* what the framing of its bay needs to know of the bust */
} ModelPreview;
/**
 * Loads the bust of a character. Every bust has the one model id, so its definition finds it.
 * @return The copy of the definition, or nullptr when the world has no bust of the character. No other one shows then.
 */
extern void *Preview_InitModelPreview(ModelPreview *, s32 id, s32 modelKind, s32 previewModelId, s32 animation, CVector3, CVector3, f32, s32);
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
 * @param bay Its open bay, whose panel says where the cartridge puts the face.
 * @return True when the preview holds its shape, false while its model is not there.
 */
extern bool Preview_Measure(ModelPreview *self, const struct PreviewBay *bay);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
