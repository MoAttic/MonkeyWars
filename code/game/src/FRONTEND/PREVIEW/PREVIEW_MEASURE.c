/**
 * @module Measures the bust of a fighter for its bay: the points of the parts it shows as they are posed, seen by the camera of the menu.
 */
#include <stdlib.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/FRONTEND_DRAWMODELPREVIEW.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "assets/pack_model.h"
#include "motech/status.h"
#include "ui/preview_bay.h"
#include "qcommon/com_opaque.h"

/** Unpacks one packed matrix record into 16 floats. Defined by the matrix code of the game. */
extern void Graphu64_UnpackFixedMatrix(float *matrix, void *record);

/** Bytes of one packed matrix record. */
static constexpr size_t MATRIX_BYTES = 64;

/** The bust under measure, and what the drawer that takes its points answers. */
static struct {
    float axis, panel;
    PreviewShape shape;
    bool whole;
    bool measured;
} s_measure;

/**
 * Sees a point of a model through the camera of the menu.
 * @param camera The camera, from the space of the bones to the picture.
 * @param bone The bone.
 * @param at The point, in the space of its bone.
 * @param point Receives its place, in heights of the picture.
 */
static void see(const float camera[16], const float bone[16], const float at[3], PreviewPoint *point) {
    float world[4], clip[4];
    for (int i = 0; i < 4; i++) {
        world[i] = bone[i] * at[0] + bone[4 + i] * at[1] + bone[8 + i] * at[2] + bone[12 + i];
    }
    for (int i = 0; i < 4; i++) {
        clip[i] = camera[i] * world[0] + camera[4 + i] * world[1] + camera[8 + i] * world[2] + camera[12 + i] * world[3];
    }
    point->x = (0.5f + 0.5f * clip[0] / clip[3]) * PREVIEW_PICTURE;
    point->y = 0.5f - 0.5f * clip[1] / clip[3];
}

/**
 * Lists the corners of the triangles a bay shows of a model.
 * @param actor The actor of the bust.
 * @param model Its model.
 * @param count Receives how many there are.
 * @return The corners, which stay until the next call.
 */
static const uint16_t *shown_corners(const struct LevelActor *actor, const Pack_Model *model, uint32_t *count) {
    static uint16_t *corners;
    static uint32_t capacity;
    if (model->index_count > capacity) {
        uint16_t *grown = realloc(corners, model->index_count * sizeof *grown);
        if (grown == NULL) {
            G_Fatal("Preview_Measure: no memory for %u corners", (unsigned)model->index_count);
        }
        corners = grown;
        capacity = model->index_count;
    }
    *count = 0;
    for (uint32_t i = 0; corners != NULL && i < model->part_count; i++) {
        const Pack_ModelPart *part = &model->parts[i];
        if (Preview_PartShows(actor, part->mode)) {
            memcpy(corners + *count, model->indices + part->first_index, part->index_count * sizeof *corners);
            *count += part->index_count;
        }
    }
    return corners;
}

/**
 * Takes the place of the drawer of a bust: it measures the points and draws nothing.
 * @param actor The actor of the bust, posed.
 * @param behavior Its behavior.
 * @param settings The model it is drawn with.
 */
static void measure(struct LevelActor *actor, struct Dest *behavior, struct ActorRenderSettings *settings) {
    static PreviewPoint *points;
    static uint32_t capacity;
    (void)behavior;
    const Pack_Model *model = Geometry_ModelPack(Geometry_ModelBlockKey(*settings->view));
    const uint8_t *records = actor->animationMatrices;
    if (records == NULL || model->vertex_count == 0) {
        return;
    }
    if (model->vertex_count > capacity) {
        PreviewPoint *grown = realloc(points, model->vertex_count * sizeof *grown);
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
            Graphu64_UnpackFixedMatrix(bone, Com_Opaque(records + carries * MATRIX_BYTES));
            held = carries;
        }
        see(g_gameSession.players->rendering.viewProjection, bone, model->vertices[i].position, &points[i]);
        points[i].bone = carries;
    }
    PreviewMesh bust = {.points = points, .count = model->vertex_count};
    bust.indices = shown_corners(actor, model, &bust.index_count);
    const int status = s_measure.whole ? PreviewShape_MeasureWhole(&bust, &s_measure.shape)
                                       : PreviewShape_Measure(&bust, s_measure.axis, s_measure.panel, &s_measure.shape);
    s_measure.measured = status == MOTECH_OK;
}

bool Preview_Measure(ModelPreview *self, const PreviewBay *bay) {
    if (self->measured) {
        return true;
    }
    s_measure.axis = 0.5f * (bay->panel.x0 + bay->panel.x1);
    s_measure.panel = bay->panel.x1 - bay->panel.x0;
    s_measure.whole = self->whole;
    s_measure.measured = false;
    Preview_DrawThrough(self, measure);
    if (s_measure.measured) {
        self->shape = s_measure.shape;
        self->measured = true;
    }
    return s_measure.measured;
}
