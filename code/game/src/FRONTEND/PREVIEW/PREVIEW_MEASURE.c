/**
 * @module Measures the bust of a fighter for its bay: the points of its model as they are posed, seen by the camera of the menu.
 */
#include <stdlib.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "assets/pack_model.h"
#include "motech/status.h"

/** Unpacks one packed matrix record into 16 floats. Defined by the matrix code of the game. */
extern void Graphu64_UnpackFixedMatrix(float *matrix, void *record);

/** Bytes of one packed matrix record. */
static constexpr size_t MATRIX_BYTES = 64;
/** The shape of the picture the menu camera draws. */
static constexpr float PICTURE = 4.0f / 3.0f;

/** The bust under measure, and what the drawer that takes its points answers. */
static struct {
    float axis, panel;
    PortraitShape shape;
    bool measured;
    bool follows; /* only the head of the shape is looked for, and its middle goes to head */
    float head;
} s_measure;

/**
 * Sees a point of a model through the camera of the menu.
 * @param camera The camera, from the space of the bones to the picture.
 * @param bone The bone.
 * @param at The point, in the space of its bone.
 * @param point Receives its place, in heights of the picture.
 */
static void see(const float camera[16], const float bone[16], const float at[3], PortraitPoint *point) {
    float world[4], clip[4];
    for (int i = 0; i < 4; i++) {
        world[i] = bone[i] * at[0] + bone[4 + i] * at[1] + bone[8 + i] * at[2] + bone[12 + i];
    }
    for (int i = 0; i < 4; i++) {
        clip[i] = camera[i] * world[0] + camera[4 + i] * world[1] + camera[8 + i] * world[2] + camera[12 + i] * world[3];
    }
    point->x = (0.5f + 0.5f * clip[0] / clip[3]) * PICTURE;
    point->y = 0.5f - 0.5f * clip[1] / clip[3];
}

/**
 * Takes the place of the drawer of a bust: it measures the points and draws nothing.
 * @param actor The actor of the bust, posed.
 * @param behavior Its behavior.
 * @param settings The model it is drawn with.
 */
static void measure(struct LevelActor *actor, struct Dest *behavior, struct ActorRenderSettings *settings) {
    static PortraitPoint *points;
    static uint32_t capacity;
    (void)behavior;
    const Pack_Model *model = Geometry_ModelPack(Geometry_ModelBlockKey(*settings->view));
    const uint8_t *records = actor->animationMatrices;
    if (records == NULL || model->vertex_count == 0) {
        return;
    }
    if (model->vertex_count > capacity) {
        PortraitPoint *grown = realloc(points, model->vertex_count * sizeof *grown);
        if (grown == NULL) {
            G_Fatal("Preview_Measure: no memory for %u points", (unsigned)model->vertex_count);
        }
        points = grown;
        capacity = model->vertex_count;
    }
    float bone[16];
    uint32_t held = UINT32_MAX;
    for (uint32_t i = 0; i < model->vertex_count; i++) {
        const uint32_t carries = model->vertex_bones != NULL ? model->vertex_bones[i] : 0;
        if (carries != held) {
            Graphu64_UnpackFixedMatrix(bone, (void *)(records + carries * MATRIX_BYTES));
            held = carries;
        }
        see(g_gameSession.players->rendering.viewProjection, bone, model->vertices[i].position, &points[i]);
        points[i].bone = carries;
    }
    if (s_measure.follows) {
        s_measure.measured = Portrait_BoneMiddle(points, model->vertex_count, s_measure.shape.bone, &s_measure.head) == MOTECH_OK;
        return;
    }
    s_measure.measured = Portrait_Measure(points, model->vertex_count, model->indices, model->index_count, s_measure.axis,
                                          s_measure.panel, &s_measure.shape) == MOTECH_OK;
}

bool Preview_Measure(ModelPreview *self, f32 axis, f32 panel) {
    if (self->measured) {
        return true;
    }
    s_measure.axis = axis;
    s_measure.panel = panel;
    s_measure.measured = false;
    s_measure.follows = false;
    Preview_DrawThrough(self, measure);
    if (s_measure.measured) {
        self->shape = s_measure.shape;
        self->measured = true;
    }
    return s_measure.measured;
}

bool Preview_FollowHead(ModelPreview *self, f32 *middle) {
    s_measure.shape = self->shape;
    s_measure.measured = false;
    s_measure.follows = true;
    Preview_DrawThrough(self, measure);
    if (s_measure.measured) {
        *middle = s_measure.head;
    }
    return s_measure.measured;
}
