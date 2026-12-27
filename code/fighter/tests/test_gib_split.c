/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cut of a fighter: a smooth skin over one seam, a whole figure of rigid pieces, the two legs in every stance, the box
 * of a slanted part and the parts of a model that are not drawn. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "fighter/gib_split.h"
#include "gib_figure.h"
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
    Test_Check(split.parts[GIB_HEAD].box.drawn && !split.parts[GIB_LEFT_LEG].box.drawn, "only two parts are drawn");
    float lowest = INFINITY;
    const GibPart *head = &split.parts[GIB_HEAD];
    for (uint32_t v = head->first_triangle * 3; v < (head->first_triangle + head->triangle_count) * 3; ++v) {
        const MoTechVec3 at = motech_vec3_add(head->box.center,
                                              motech_quat_rotate(head->box.rotation, split.vertices[v].position));
        lowest = fminf(lowest, at.y);
    }
    Test_Check(fabsf(lowest - 0.5f) < 0.01f, "the head is cut at the seam plane");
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
    bool drawn[BONES];
    for (uint32_t b = 0; b < BONES; ++b) {
        drawn[b] = true;
    }
    const GibSource source = {.model = &model, .drawn = drawn, .posed = (const float (*)[16])posed, .parents = PARENTS,
                              .joints = JOINTS, .bone_count = BONES, .units = 100, .right = {1, 0, 0},
                              .cap_color = {0.4f, 0, 0, 1}};
    GibCut cut;
    Test_Check(Gib_Cut(&source, &cut) == MOTECH_OK, "the figure comes apart");
    static const uint32_t pieces[GIB_PARTS] = {2, 1, 2, 2, 2, 2}; /* bones in each part */
    for (int p = 0; p < GIB_PARTS; ++p) {
        const Pack_Model *part = &cut.models[p];
        Test_Check(cut.boxes[p].drawn && part->bone_count == 1 && part->material_count == 2, "six parts, one bone each");
        Test_Check(part->part_count == pieces[p] + 1, "every piece of the skin, and a cap over the joint");
        Test_Check(part->parts[part->part_count - 1].material == 1, "the cap has the material added for it");
        for (uint32_t i = 0; i < part->index_count; ++i) {
            Test_Check(part->indices[i] < part->vertex_count, "an index names a vertex");
        }
    }
    Test_Check(cut.boxes[GIB_HEAD].center.y > 1.6f && cut.boxes[GIB_LEFT_LEG].center.y < 0.5f &&
                   cut.boxes[GIB_RIGHT_LEG].center.y < 0.5f,
               "head on top, legs below");
    Test_Check(cut.boxes[GIB_LEFT_LEG].center.x < -0.05f && cut.boxes[GIB_RIGHT_LEG].center.x > 0.05f,
               "each leg on its side");
    Test_Check(cut.boxes[GIB_LEFT_ARM].center.x < -0.2f && cut.boxes[GIB_RIGHT_ARM].center.x > 0.2f,
               "a hand that hangs by the hips is part of its arm");
    GibFigure_FreeCut(&cut);
}

static constexpr float LEG_HEIGHT = 0.5f; /* the share of the height where the legs end */
static const GibRig UPRIGHT = {{0, 1, 0}, {1, 0, 0}, 0.83f, LEG_HEIGHT, 0.1f};

/* Labels a skeleton whose bones have their middles at some places, with the joints there too. */
static void label(const int32_t *parents, const MoTechVec3 *places, uint32_t count, uint8_t *parts, GibSeam *seams) {
    const GibSkeleton skeleton = {parents, places, places, count};
    Test_Check(Gib_LabelBones(&skeleton, &UPRIGHT, parts, seams) == MOTECH_OK, "a sound skeleton is labelled");
}

/* A stride may bring a foot over to the other side. It stays with the leg it hangs on. */
static void check_crossed_legs(void) {
    enum { COUNT = 9 };
    static const int32_t parents[COUNT] = {-1, 0, 1, 0, 3, 4, 0, 6, 7};
    static const MoTechVec3 places[COUNT] = {{0, 1.0f, 0},      {0, 1.4f, 0},      {0, 1.8f, 0},
                                             {-0.1f, 0.8f, 0},  {0.02f, 0.4f, 0},  {0.2f, 0, 0},
                                             {0.1f, 0.8f, 0},   {-0.02f, 0.4f, 0}, {-0.2f, 0.1f, 0}};
    uint8_t parts[COUNT];
    GibSeam seams[GIB_PARTS - 1];
    label(parents, places, COUNT, parts, seams);
    for (int i = 3; i < 6; ++i) {
        Test_Check(parts[i] == GIB_LEFT_LEG && parts[i + 3] == GIB_RIGHT_LEG, "a crossed foot stays with its own leg");
    }
    Test_Check(parts[0] == GIB_TORSO && parts[1] == GIB_TORSO && parts[2] == GIB_HEAD, "the rest is no leg");
    Test_Check(seams[GIB_LEFT_LEG - 1].point.x < 0 && seams[GIB_RIGHT_LEG - 1].point.x > 0, "each hip has its own seam");
    Test_Check(seams[GIB_LEFT_LEG - 1].normal.y < 0 && seams[GIB_RIGHT_LEG - 1].normal.y < 0, "that faces into the leg");
}

/* Hips under the middle of the figure hold both legs. They never go with one, nor do they tie the two together. */
static void check_low_hips(void) {
    enum { COUNT = 8 };
    static const int32_t above[COUNT] = {-1, 0, 1, 1, 3, 1, 5, 5}; /* the chest carries the hips */
    static const MoTechVec3 places[COUNT] = {{0, 1.2f, 0},     {0, 0.8f, 0},      {0, 1.9f, 0},     {-0.1f, 0.5f, 0},
                                             {-0.1f, 0, 0},    {0.1f, 0.5f, 0},   {0.1f, 0, 0},     {0.16f, 0.4f, 0}};
    uint8_t parts[COUNT];
    GibSeam seams[GIB_PARTS - 1];
    label(above, places, COUNT, parts, seams);
    Test_Check(parts[1] == GIB_TORSO, "low hips stay with the torso");
    Test_Check(parts[3] == GIB_LEFT_LEG && parts[4] == GIB_LEFT_LEG, "the left leg is whole");
    Test_Check(parts[5] == GIB_RIGHT_LEG && parts[6] == GIB_RIGHT_LEG && parts[7] == GIB_RIGHT_LEG,
               "the right leg keeps its shin and its holster");

    static const int32_t hang[4] = {-1, 0, 1, 1}; /* the root stands at the feet and carries all */
    static const MoTechVec3 feet[4] = {{0, 0, 0}, {0, 1.0f, 0}, {0, 1.9f, 0}, {0.05f, 0.3f, 0}};
    label(hang, feet, 4, parts, seams);
    Test_Check(parts[0] == GIB_TORSO && parts[1] == GIB_TORSO && parts[2] == GIB_HEAD, "a root at the feet is no leg");
    Test_Check(parts[3] == GIB_RIGHT_LEG, "one leg alone goes to its side");
}

/* The box of a part is as small at every heading as at the first, and it is the drawn skin that fills it. */
static void check_boxes(void) {
    static GibFigure figure;
    float first[GIB_PARTS] = {0};
    for (int step = 0; step < 5; ++step) {
        GibFigure_Make(&figure, 0.7f * (float)step, 0.0f);
        GibCut cut;
        Test_Check(Gib_Cut(&figure.source, &cut) == MOTECH_OK, "the figure comes apart at every heading");
        for (int p = 0; p < GIB_PARTS; ++p) {
            const GibBox *box = &cut.boxes[p];
            MoTechVec3 low = {INFINITY, INFINITY, INFINITY}, high = {-INFINITY, -INFINITY, -INFINITY};
            for (uint32_t v = 0; v < cut.models[p].vertex_count; ++v) {
                const float *at = cut.models[p].vertices[v].position;
                low = motech_vec3(fminf(low.x, at[0]), fminf(low.y, at[1]), fminf(low.z, at[2]));
                high = motech_vec3(fmaxf(high.x, at[0]), fmaxf(high.y, at[1]), fmaxf(high.z, at[2]));
            }
            const MoTechVec3 half = motech_vec3_scale(box->half, FIGURE_UNITS);
            Test_Check(motech_vec3_largest(motech_vec3_sub(high, half)) < 0.01f &&
                           motech_vec3_largest(motech_vec3_add(low, half)) < 0.01f,
                       "the skin touches every side of the box");
            const float volume = box->half.x * box->half.y * box->half.z;
            first[p] = step == 0 ? volume : first[p];
            Test_Check(volume < 1.15f * first[p] && volume > 0.85f * first[p], "the heading does not grow the box");
        }
        GibFigure_FreeCut(&cut);
    }
}

/* A flag the fighter does not carry is in the model and on no screen, so it is in no part and no box. */
static void check_hidden(void) {
    static GibFigure figure;
    GibFigure_Make(&figure, 0.0f, 0.0f);
    GibCut bare, flagged;
    Test_Check(Gib_Cut(&figure.source, &bare) == MOTECH_OK, "without the flag");
    figure.drawn[FIGURE_BONES] = true;
    Test_Check(Gib_Cut(&figure.source, &flagged) == MOTECH_OK, "with the flag");
    float least = 0.0f, most = 0.0f; /* the longest half side of any part */
    uint32_t pieces = 0;
    for (int p = 0; p < GIB_PARTS; ++p) {
        least = fmaxf(least, motech_vec3_largest(bare.boxes[p].half));
        most = fmaxf(most, motech_vec3_largest(flagged.boxes[p].half));
        pieces += bare.models[p].part_count;
    }
    Test_Check(least < 0.5f && most > 0.65f, "a hidden flag makes no box larger");
    Test_Check(pieces == FIGURE_BONES + GIB_PARTS, "the models hold the bones and a cap each, and no flag");
    GibFigure_FreeCut(&bare);
    GibFigure_FreeCut(&flagged);
    figure.source.drawn = nullptr;
    Test_Check(Gib_Cut(&figure.source, &bare) == MOTECH_ERR_INVALID, "a source says what is drawn");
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
    check_crossed_legs();
    check_low_hips();
    check_boxes();
    check_hidden();
    check_refusals();
    return 0;
}
