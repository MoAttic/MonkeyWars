/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cut of a fighter: a smooth skin over one seam, and a whole figure of rigid pieces. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "fighter/gib_split.h"
#include "motech/status.h"
#include "test_check.h"

/* A tetrahedron whose tip is the head and whose base is the torso: three triangles cross the seam. */
static void check_smooth(void) {
    const MoTechVec3 tip = {0, 1, 0}, a = {-1, 0, -1}, b = {1, 0, -1}, c = {0, 0, 1};
    const MoTechVec3 corners[12] = {tip, a, b, tip, b, c, tip, c, a, a, c, b};
    MoTechSceneVertex vertices[12];
    uint8_t parts[12];
    const uint32_t surfaces[4] = {0, 0, 0, 0};
    for (int i = 0; i < 12; ++i) {
        vertices[i] = (MoTechSceneVertex){.position = corners[i], .normal = {0, 1, 0}, .color = {1, 1, 1, 1}};
        parts[i] = corners[i].y > 0.5f ? GIB_HEAD : GIB_TORSO;
    }
    GibMesh mesh = {.vertices = vertices, .parts = parts, .surfaces = surfaces, .triangle_count = 4,
                    .cap_color = {0.5f, 0, 0, 1}};
    for (int i = 0; i < GIB_PARTS - 1; ++i) {
        mesh.seams[i] = (GibSeam){{0, 0.5f, 0}, {0, 1, 0}, 0.1f};
    }
    GibSplit split;
    Test_Check(Gib_Split(&mesh, &split) == MOTECH_OK, "the tetrahedron splits");
    uint32_t caps[GIB_PARTS] = {0};
    for (int p = 0; p < GIB_PARTS; ++p) {
        const GibPart *part = &split.parts[p];
        for (uint32_t t = part->first_triangle; t < part->first_triangle + part->triangle_count; ++t) {
            caps[p] += split.surfaces[t] == GIB_CAP;
        }
    }
    Test_Check(caps[GIB_HEAD] == 3 && caps[GIB_TORSO] == 3, "each side of the cut is closed");
    Test_Check(split.parts[GIB_HEAD].box.drawn && !split.parts[GIB_LEGS].box.drawn, "only two parts are drawn");
    Test_Check(fabsf(split.parts[GIB_HEAD].box.center.y - 0.75f) < 0.01f, "the head is cut at the seam plane");
    Gib_SplitFree(&split);
    mesh.triangle_count = 0;
    Test_Check(Gib_Split(&mesh, &split) == MOTECH_ERR_INVALID && split.vertices == nullptr, "no triangle is refused");
}

/* Pelvis, chest, head, both arms with hands, both legs with feet. A hand hangs below the hips. */
enum { BONES = 11 };
static const int32_t PARENTS[BONES] = {-1, 0, 1, 1, 3, 1, 5, 0, 0, 7, 8};
static const MoTechVec3 JOINTS[BONES] = {
    {0.0f, 1.0f, 0},   {0.0f, 1.35f, 0},  {0.0f, 1.75f, 0}, {-0.3f, 1.4f, 0}, {-0.35f, 0.8f, 0}, {0.3f, 1.4f, 0},
    {0.35f, 0.8f, 0},  {-0.1f, 0.45f, 0}, {0.1f, 0.45f, 0}, {-0.1f, 0.05f, 0}, {0.1f, 0.05f, 0}};

static void free_model(Pack_Model *model) {
    for (uint32_t i = 0; i < model->material_count; ++i) {
        free(model->materials[i].images);
    }
    free(model->materials);
    free(model->vertices);
    free(model->normals);
    free(model->indices);
    free(model->parts);
}

static void check_figure(void) {
    static R_Vertex vertices[BONES * 4];
    static uint16_t indices[BONES * 12];
    static Pack_ModelPart parts[BONES];
    static float posed[BONES][16];
    static const uint16_t faces[12] = {0, 2, 1, 0, 1, 3, 0, 3, 2, 1, 2, 3};
    static const float corners[4][3] = {{-5, -5, -5}, {5, -5, -5}, {0, 5, -5}, {0, 0, 5}};
    R_MaterialDef material = {0};
    for (uint32_t b = 0; b < BONES; ++b) {
        for (uint32_t v = 0; v < 4; ++v) {
            memcpy(vertices[b * 4 + v].position, corners[v], sizeof corners[v]);
        }
        for (uint32_t i = 0; i < 12; ++i) {
            indices[b * 12 + i] = (uint16_t)(b * 4 + faces[i]);
        }
        parts[b] = (Pack_ModelPart){.first_index = b * 12, .index_count = 12, .bone = b};
        posed[b][0] = posed[b][5] = posed[b][10] = posed[b][15] = 1;
        posed[b][12] = JOINTS[b].x * 100, posed[b][13] = JOINTS[b].y * 100, posed[b][14] = JOINTS[b].z * 100;
    }
    const Pack_Model model = {.vertices = vertices, .indices = indices, .parts = parts, .materials = &material,
                              .vertex_count = BONES * 4, .index_count = BONES * 12, .part_count = BONES,
                              .material_count = 1, .bone_count = BONES};
    const GibSource source = {.model = &model, .posed = (const float (*)[16])posed, .parents = PARENTS,
                              .joints = JOINTS, .bone_count = BONES, .units = 100, .right = {1, 0, 0},
                              .cap_color = {0.4f, 0, 0, 1}};
    GibCut cut;
    Test_Check(Gib_Cut(&source, &cut) == MOTECH_OK, "the figure comes apart");
    static const uint32_t pieces[GIB_PARTS] = {2, 1, 2, 2, 4}; /* bones in each part */
    for (int p = 0; p < GIB_PARTS; ++p) {
        const Pack_Model *part = &cut.models[p];
        Test_Check(cut.boxes[p].drawn && part->bone_count == 1 && part->material_count == 2, "five parts, one bone each");
        Test_Check(part->part_count == pieces[p] + 1, "every piece of the skin, and a cap over the joint");
        Test_Check(part->parts[part->part_count - 1].material == 1, "the cap has the material added for it");
        for (uint32_t i = 0; i < part->index_count; ++i) {
            Test_Check(part->indices[i] < part->vertex_count, "an index names a vertex");
        }
    }
    Test_Check(cut.boxes[GIB_HEAD].center.y > 1.6f && cut.boxes[GIB_LEGS].center.y < 0.5f, "head on top, legs below");
    Test_Check(cut.boxes[GIB_LEFT_ARM].center.x < -0.2f && cut.boxes[GIB_RIGHT_ARM].center.x > 0.2f,
               "a hand that hangs by the hips is part of its arm");
    for (int p = 0; p < GIB_PARTS; ++p) {
        free_model(&cut.models[p]);
    }
}

static void check_refusals(void) {
    const int32_t bad[2] = {-1, 1};
    const MoTechVec3 places[2] = {{0, 0, 0}, {0, 1, 0}};
    const GibSkeleton skeleton = {bad, places, places, 2};
    const GibRig rig = {{0, 1, 0}, {1, 0, 0}, 0.83f, 0.5f, 0.1f};
    uint8_t parts[2];
    GibSeam seams[GIB_PARTS - 1];
    Test_Check(Gib_LabelBones(&skeleton, &rig, parts, seams) == MOTECH_ERR_INVALID, "a bone under itself is refused");
    GibCut cut;
    Test_Check(Gib_Cut(nullptr, &cut) == MOTECH_ERR_INVALID, "no source is refused");
}

int main(void) {
    check_smooth();
    check_figure();
    check_refusals();
    return 0;
}
