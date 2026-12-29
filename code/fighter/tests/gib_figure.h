/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file gib_figure.h
 * @brief A fighter in the middle of a stride, made in code: one block for each of its 11 bones, slanted as in a run, and a
 * wide flag on its back that a test may hide. It turns to any heading, so no limb stands along an axis of the world. Its gib sheet
 * counts in the stride itself, before the heading, and cuts each limb a little below its joint.
 */
#ifndef GIB_FIGURE_H
#define GIB_FIGURE_H

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "fighter/gib_split.h"
#include "motech/ragdoll_anatomy.h"

enum { FIGURE_BONES = 11, FIGURE_PIECES = FIGURE_BONES + 1, FIGURE_CORNERS = 8, FIGURE_SIDES = 36 };
static constexpr float FIGURE_UNITS = 100.0f;

typedef struct GibFigure {
    R_Vertex vertices[FIGURE_PIECES * FIGURE_CORNERS];
    uint16_t indices[FIGURE_PIECES * FIGURE_SIDES];
    Pack_ModelPart parts[FIGURE_PIECES];
    bool drawn[FIGURE_PIECES];
    float posed[FIGURE_BONES][16];
    MoTechVec3 joints[FIGURE_BONES];
    R_MaterialDef material;
    Pack_Model model;
    float standing[FIGURE_BONES][16];
    GibSheet sheet;
    GibSource source; /* points into this figure, so it is never copied */
} GibFigure;

/* Where each outer part starts, and the bounds of its left side or of the head. */
static constexpr float FIGURE_STUMP = 0.04f; /* metres of a limb that stay on the torso */
static const uint32_t FIGURE_ROOTS[GIB_PARTS] = {[GIB_HEAD] = 2, [GIB_LEFT_ARM] = 3, [GIB_RIGHT_ARM] = 5, [GIB_LEFT_LEG] = 7, [GIB_RIGHT_LEG] = 9};
static const uint8_t FIGURE_OWNERS[FIGURE_BONES] = {[2] = GIB_HEAD,     [3] = GIB_LEFT_ARM, [4] = GIB_LEFT_ARM,  [5] = GIB_RIGHT_ARM, [6] = GIB_RIGHT_ARM,
                                                    [7] = GIB_LEFT_LEG, [8] = GIB_LEFT_LEG, [9] = GIB_RIGHT_LEG, [10] = GIB_RIGHT_LEG};
static const GibRegion FIGURE_REGIONS[GIB_PARTS] = {
    [GIB_TORSO] = {.low = {-0.5f, 0.7f, -0.5f}, .high = {0.5f, 1.7f, 0.5f}},
    [GIB_HEAD] = {.low = {-0.3f, 1.4f, -0.3f}, .high = {0.3f, 2.0f, 0.4f}},
    [GIB_LEFT_ARM] = {.low = {-0.6f, 0.7f, -0.6f}, .high = {-0.1f, 1.6f, 0.7f}},
    [GIB_RIGHT_ARM] = {.low = {0.1f, 0.7f, -0.6f}, .high = {0.6f, 1.6f, 0.7f}},
    [GIB_LEFT_LEG] = {.low = {-0.4f, -0.2f, -0.9f}, .high = {0.0f, 1.1f, 0.6f}},
    [GIB_RIGHT_LEG] = {.low = {0.0f, -0.2f, -0.9f}, .high = {0.4f, 1.1f, 0.6f}}};

/* Pelvis, chest, head, both arms and both legs of two bones. Its left is at -x. The legs swing to front and back. */
static const int32_t FIGURE_PARENTS[FIGURE_BONES] = {-1, 0, 1, 1, 3, 1, 5, 0, 7, 0, 9};
static const MoTechVec3 FIGURE_FROM[FIGURE_BONES] = {
    {0.0f, 0.95f, 0.0f},   {0.0f, 1.15f, 0.0f},   {0.0f, 1.55f, 0.03f},   {-0.2f, 1.45f, 0.0f}, {-0.3f, 1.2f, -0.15f},
    {0.2f, 1.45f, 0.0f},   {0.3f, 1.2f, 0.15f},   {-0.1f, 0.92f, 0.0f},   {-0.11f, 0.52f, 0.2f}, {0.1f, 0.92f, 0.0f},
    {0.11f, 0.5f, -0.18f}};
static const MoTechVec3 FIGURE_TO[FIGURE_BONES] = {
    {0.0f, 1.15f, 0.0f},   {0.0f, 1.5f, 0.03f},  {0.0f, 1.8f, 0.05f},    {-0.3f, 1.2f, -0.15f}, {-0.28f, 1.05f, 0.1f},
    {0.3f, 1.2f, 0.15f},   {0.28f, 1.3f, 0.4f},  {-0.11f, 0.52f, 0.2f},  {-0.12f, 0.08f, 0.12f}, {0.11f, 0.5f, -0.18f},
    {0.12f, 0.2f, -0.5f}};
/* Which joint of a body ties each bone to its parent. */
static const uint32_t FIGURE_ANATOMIES[FIGURE_BONES] = {
    0, MOTECH_ANATOMY_SPINE, MOTECH_ANATOMY_NECK, MOTECH_ANATOMY_SHOULDER, MOTECH_ANATOMY_ELBOW, MOTECH_ANATOMY_SHOULDER,
    MOTECH_ANATOMY_ELBOW, MOTECH_ANATOMY_HIP, MOTECH_ANATOMY_KNEE, MOTECH_ANATOMY_HIP, MOTECH_ANATOMY_KNEE};
static const float FIGURE_THICK[FIGURE_BONES] = {0.12f, 0.15f, 0.1f, 0.05f, 0.045f, 0.05f, 0.045f, 0.08f, 0.06f, 0.08f, 0.06f};

/* Stands the figure of a stride straight. Each bone has y along it, so the trunk turns it up and a limb down. */
static inline void GibFigure_Stance(const MoTechPose *bind, MoTechQuat facing, MoTechPose *out) {
    const MoTechQuat back = motech_quat_inverse(facing);
    for (uint32_t b = 0; b < FIGURE_BONES; ++b) {
        const MoTechQuat own = motech_quat_normalize(motech_quat_mul(back, bind[b].rotation));
        const MoTechVec3 y = motech_quat_rotate(own, motech_vec3(0.0f, 1.0f, 0.0f));
        const float up = b < 3 ? 1.0f : -1.0f;
        /* the shortest turn of the bone onto the line it hangs on */
        const MoTechQuat turn = motech_quat_normalize(motech_quat(-y.z * up, 0.0f, y.x * up, 1.0f + y.y * up));
        out[b] = (MoTechPose){{0.0f, 0.0f, 0.0f}, motech_quat_normalize(motech_quat_mul(turn, own))};
        if (b > 0) {
            const uint32_t above = (uint32_t)FIGURE_PARENTS[b];
            const MoTechVec3 way = motech_vec3_sub(bind[b].position, bind[above].position);
            const MoTechVec3 held = motech_quat_rotate(motech_quat_inverse(bind[above].rotation), way);
            out[b].position = motech_vec3_add(out[above].position, motech_quat_rotate(out[above].rotation, held));
        }
    }
}

static inline void GibFigure_Block(GibFigure *f, uint32_t piece, uint32_t bone, MoTechVec3 low, MoTechVec3 high) {
    static const uint16_t faces[FIGURE_SIDES] = {0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5, 0, 1, 5, 0, 5, 4,
                                                 2, 6, 7, 2, 7, 3, 0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6};
    for (uint32_t c = 0; c < FIGURE_CORNERS; ++c) {
        const float at[3] = {(c & 1u) != 0 ? high.x : low.x, (c & 2u) != 0 ? high.y : low.y,
                             (c & 4u) != 0 ? high.z : low.z};
        for (int axis = 0; axis < 3; ++axis) {
            f->vertices[piece * FIGURE_CORNERS + c].position[axis] = at[axis] * FIGURE_UNITS;
        }
    }
    for (uint32_t i = 0; i < FIGURE_SIDES; ++i) {
        f->indices[piece * FIGURE_SIDES + i] = (uint16_t)(piece * FIGURE_CORNERS + faces[i]);
    }
    f->parts[piece] = (Pack_ModelPart){.first_index = piece * FIGURE_SIDES, .index_count = FIGURE_SIDES, .bone = bone};
}

/* The sheet of the figure: a cut across the first bone of each outer part. */
static inline void GibFigure_Sheet(GibSheet *sheet) {
    *sheet = (GibSheet){.skin = {.texture = "textures/gibs/flesh.png"}};
    memcpy(sheet->owners, FIGURE_OWNERS, sizeof FIGURE_OWNERS);
    memcpy(sheet->regions, FIGURE_REGIONS, sizeof FIGURE_REGIONS);
    for (size_t p = GIB_HEAD; p < GIB_PARTS; ++p) {
        const uint32_t bone = FIGURE_ROOTS[p];
        const MoTechVec3 along = motech_vec3_normalize(motech_vec3_sub(FIGURE_TO[bone], FIGURE_FROM[bone]));
        sheet->regions[p].point = motech_vec3_add(FIGURE_FROM[bone], motech_vec3_scale(along, FIGURE_STUMP));
        sheet->regions[p].normal = along;
    }
}

/* Stands the figure at a height over the origin, turned to a heading. */
static inline void GibFigure_Make(GibFigure *f, float heading, float height) {
    *f = (GibFigure){0};
    const MoTechQuat facing = {0.0f, sinf(0.5f * heading), 0.0f, cosf(0.5f * heading)};
    for (uint32_t b = 0; b < FIGURE_BONES; ++b) {
        const MoTechVec3 along = motech_vec3_sub(FIGURE_TO[b], FIGURE_FROM[b]);
        const MoTechVec3 y = motech_vec3_normalize(along);
        const MoTechVec3 x = motech_vec3_normalize(motech_vec3_cross(y, motech_vec3(0.0f, 0.0f, 1.0f)));
        const MoTechVec3 axes[3] = {x, y, motech_vec3_cross(x, y)};
        for (int column = 0; column < 3; ++column) {
            const MoTechVec3 way = motech_quat_rotate(facing, axes[column]);
            memcpy(&f->posed[b][(size_t)column * 4], &way, sizeof way);
            const MoTechVec3 stood = motech_vec3_scale(axes[column], 1.0f / FIGURE_UNITS);
            memcpy(&f->standing[b][(size_t)column * 4], &stood, sizeof stood);
        }
        memcpy(&f->standing[b][12], &FIGURE_FROM[b], sizeof FIGURE_FROM[b]);
        f->standing[b][15] = 1.0f;
        f->joints[b] = motech_quat_rotate(facing, FIGURE_FROM[b]);
        f->joints[b].y += height;
        const MoTechVec3 at = motech_vec3_scale(f->joints[b], FIGURE_UNITS);
        memcpy(&f->posed[b][12], &at, sizeof at);
        f->posed[b][15] = 1.0f;
        const float thick = FIGURE_THICK[b];
        GibFigure_Block(f, b, b, motech_vec3(-thick, 0.0f, -thick), motech_vec3(thick, motech_vec3_length(along), thick));
        f->drawn[b] = true;
    }
    GibFigure_Block(f, FIGURE_BONES, 1, motech_vec3(-0.6f, 0.0f, -0.9f), motech_vec3(0.6f, 1.4f, -0.2f));
    f->model = (Pack_Model){.vertices = f->vertices, .indices = f->indices, .parts = f->parts, .materials = &f->material,
                            .vertex_count = FIGURE_PIECES * FIGURE_CORNERS, .index_count = FIGURE_PIECES * FIGURE_SIDES,
                            .part_count = FIGURE_PIECES, .material_count = 1, .bone_count = FIGURE_BONES};
    GibFigure_Sheet(&f->sheet);
    f->source = (GibSource){.model = &f->model, .drawn = f->drawn, .posed = (const float (*)[16])f->posed,
                            .standing = (const float (*)[16])f->standing, .bone_count = FIGURE_BONES,
                            .units = FIGURE_UNITS, .sheet = &f->sheet, .color = {0.4f, 0.0f, 0.0f}};
}

static inline void GibFigure_FreeCut(GibCut *cut) {
    for (int p = 0; p < GIB_PARTS; ++p) {
        Pack_Model *model = &cut->models[p];
        for (uint32_t i = 0; i < model->material_count; ++i) {
            free(model->materials[i].images);
        }
        free(model->materials);
        free(model->vertices);
        free(model->normals);
        free(model->indices);
        free(model->parts);
    }
    *cut = (GibCut){0};
}

/* Where a vertex of a part is drawn while its body has a place and a turn, in metres. */
static inline MoTechVec3 GibFigure_Drawn(const Pack_Model *model, uint32_t vertex, MoTechVec3 place, MoTechQuat turn) {
    const float *p = model->vertices[vertex].position;
    const MoTechVec3 own = motech_vec3_scale(motech_vec3(p[0], p[1], p[2]), 1.0f / FIGURE_UNITS);
    return motech_vec3_add(place, motech_quat_rotate(turn, own));
}

#endif
