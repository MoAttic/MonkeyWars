/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cut of a fighter by its sheet: a plane over a smooth skin that the pose bends, a triangle between two legs, skin that is open,
 * a whole figure, the box of a slanted part, the skin of the caps and the parts of a model that are not drawn. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fighter/gib_split.h"
#include "gib_figure.h"
#include "motech/status.h"
#include "test_check.h"

/* Cuts of a plane at a height, for every part. */
static void level_cuts(GibRegion regions[GIB_PARTS], float height) {
    for (int p = 0; p < GIB_PARTS; ++p) {
        regions[p] = (GibRegion){{-9, -9, -9}, {9, 9, 9}, {0, height, 0}, {0, 1, 0}};
    }
}

/* A corner of a part as the mesh had it: in the world and not in the space of the box. */
static MoTechVec3 world_corner(const GibSplit *split, int part, uint32_t corner) {
    const GibBox *box = &split->parts[part].box;
    return motech_vec3_add(box->center, motech_quat_rotate(box->rotation, split->vertices[corner].position));
}

static uint32_t caps_of(const GibSplit *split, int part) {
    const GibPart *gib = &split->parts[part];
    uint32_t caps = 0;
    for (uint32_t t = gib->first_triangle; t < gib->first_triangle + gib->triangle_count; ++t) {
        caps += split->surfaces[t] == GIB_CAP;
    }
    return caps;
}

/* The area of the skin of a part, without its caps. */
static float skin_area(const GibSplit *split, int part) {
    const GibPart *gib = &split->parts[part];
    float area = 0.0f;
    for (uint32_t t = gib->first_triangle; t < gib->first_triangle + gib->triangle_count; ++t) {
        const MoTechSceneVertex *v = &split->vertices[(size_t)t * 3];
        const MoTechVec3 a = motech_vec3_sub(v[1].position, v[0].position), b = motech_vec3_sub(v[2].position, v[0].position);
        area += split->surfaces[t] == GIB_CAP ? 0.0f : 0.5f * motech_vec3_length(motech_vec3_cross(a, b));
    }
    return area;
}

/* A tetrahedron whose tip is the head and whose base is the torso. Its standing space is twice as tall as the pose, so the cut a
 * quarter of the way down shows that the plane counts there and the pose follows. */
static void check_smooth(void) {
    const MoTechVec3 tip = {0, 1, 0}, a = {-1, 0, -1}, b = {1, 0, -1}, c = {0, 0, 1};
    const MoTechVec3 corners[12] = {tip, b, a, tip, c, b, tip, a, c, a, b, c}; /* seen from outside, as every model is */
    MoTechSceneVertex vertices[12];
    MoTechVec3 standing[12];
    uint8_t parts[12];
    const uint32_t surfaces[4] = {0, 0, 0, 0};
    for (int i = 0; i < 12; ++i) {
        vertices[i] = (MoTechSceneVertex){.position = corners[i], .normal = {0, 1, 0}, .color = {1, 1, 1, 1}};
        standing[i] = motech_vec3(corners[i].x, 2.0f * corners[i].y, corners[i].z);
        parts[i] = corners[i].y > 0.5f ? GIB_HEAD : GIB_TORSO;
    }
    GibRegion regions[GIB_PARTS];
    level_cuts(regions, 1.5f);
    GibMesh mesh = {.vertices = vertices, .standing = standing, .parts = parts, .surfaces = surfaces, .triangle_count = 4,
                    .regions = regions};
    GibSplit split;
    Test_Check(Gib_Split(&mesh, &split) == MOTECH_OK, "the tetrahedron splits");
    Test_Check(caps_of(&split, GIB_HEAD) == 3 && caps_of(&split, GIB_TORSO) == 3, "each side of the cut is closed");
    Test_Check(split.parts[GIB_HEAD].box.drawn && !split.parts[GIB_LEFT_LEG].box.drawn, "only two parts are drawn");
    float lowest = INFINITY;
    const GibPart *head = &split.parts[GIB_HEAD];
    for (uint32_t v = head->first_triangle * 3; v < (head->first_triangle + head->triangle_count) * 3; ++v) {
        lowest = fminf(lowest, world_corner(&split, GIB_HEAD, v).y);
        if (split.surfaces[v / 3] == GIB_CAP) {
            const MoTechSceneVertex *at = &split.vertices[v];
            Test_Check(at->u >= 0 && at->u <= 1 && at->v >= 0 && at->v <= 1, "a cap shows the picture of the skin once");
        }
    }
    Test_Check(fabsf(lowest - 0.75f) < 0.001f, "the head is cut at the plane of the sheet");
    const MoTechVec3 wound = motech_vec3_add(head->box.center, motech_quat_rotate(head->box.rotation, head->wound));
    Test_Check(fabsf(wound.y - 0.75f) < 0.001f && fabsf(wound.x) < 0.1f, "it bleeds from the middle of the cut");
    Gib_SplitFree(&split);

    mesh.triangle_count = 1; /* one side of the tetrahedron alone, so its cut has two ends */
    Test_Check(Gib_Split(&mesh, &split) == MOTECH_OK && caps_of(&split, GIB_HEAD) == 2, "open skin is closed too");
    Gib_SplitFree(&split);
    mesh.triangle_count = 0;
    Test_Check(Gib_Split(&mesh, &split) == MOTECH_ERR_INVALID && split.vertices == nullptr, "no triangle is refused");
}

/* A triangle in the crotch reaches both legs. Each leg takes its corner at its own plane and the torso keeps what lies between. */
static void check_between_legs(void) {
    const MoTechVec3 corners[3] = {{-1, -1, 0}, {1, -1, 0}, {0, 1, 0}};
    MoTechSceneVertex vertices[3];
    for (int i = 0; i < 3; ++i) {
        vertices[i] = (MoTechSceneVertex){.position = corners[i], .normal = {0, 0, 1}};
    }
    const uint8_t parts[3] = {GIB_LEFT_LEG, GIB_RIGHT_LEG, GIB_TORSO};
    const uint32_t surfaces[1] = {0};
    GibRegion regions[GIB_PARTS];
    level_cuts(regions, 0.0f);
    regions[GIB_LEFT_LEG].point = motech_vec3(-0.5f, 0, 0), regions[GIB_LEFT_LEG].normal = motech_vec3(-1, 0, 0);
    regions[GIB_RIGHT_LEG].point = motech_vec3(0.5f, 0, 0), regions[GIB_RIGHT_LEG].normal = motech_vec3(1, 0, 0);
    const GibMesh mesh = {.vertices = vertices, .standing = corners, .parts = parts, .surfaces = surfaces, .triangle_count = 1,
                          .regions = regions};
    GibSplit split;
    Test_Check(Gib_Split(&mesh, &split) == MOTECH_OK, "the triangle splits");
    Test_Check(fabsf(skin_area(&split, GIB_LEFT_LEG) - 0.25f) < 0.001f && fabsf(skin_area(&split, GIB_RIGHT_LEG) - 0.25f) < 0.001f,
               "each leg takes its corner");
    Test_Check(fabsf(skin_area(&split, GIB_TORSO) - 1.5f) < 0.001f, "and no skin is lost");
    Gib_SplitFree(&split);
}

static void check_figure(void) {
    static GibFigure figure;
    GibFigure_Make(&figure, 0.0f, 0.0f);
    memcpy(figure.sheet.skin.texture, "textures/own.png", sizeof "textures/own.png");
    GibCut cut;
    Test_Check(Gib_Cut(&figure.source, &cut) == MOTECH_OK, "the figure comes apart");
    static const uint32_t pieces[GIB_PARTS] = {7, 1, 2, 2, 2, 2}; /* the bones in each part. The torso keeps five stumps */
    for (int p = 0; p < GIB_PARTS; ++p) {
        const Pack_Model *part = &cut.models[p];
        Test_Check(cut.boxes[p].drawn && part->bone_count == 1 && part->material_count == 2, "six parts, one bone each");
        Test_Check(part->part_count == pieces[p] + 1, "every piece of the skin, and the caps");
        const Pack_ModelPart *cap = &part->parts[part->part_count - 1];
        const R_MaterialDef *skin = &part->materials[cap->material];
        Test_Check(cap->material == 1 && (cap->flags & (uint32_t)PACK_PART_DUOTONE) != 0, "the caps have a material of their own");
        Test_Check(skin->image_count == 1 && strcmp(skin->images[0], "textures/own.png") == 0, "with the picture of the sheet");
        Test_Check(skin->env[0] == 102 && skin->env[1] == 0 && skin->prim[1] == 255, "from the colour of the flesh to white");
        Test_Check(motech_vec3_length(cut.wounds[p]) > 0.0f, "a part bleeds from its cut");
        for (uint32_t i = 0; i < part->index_count; ++i) {
            Test_Check(part->indices[i] < part->vertex_count, "an index names a vertex");
        }
    }
    Test_Check(cut.boxes[GIB_HEAD].center.y > 1.6f && cut.boxes[GIB_LEFT_LEG].center.y < 0.6f, "head on top, legs below");
    Test_Check(cut.boxes[GIB_LEFT_LEG].center.x < -0.05f && cut.boxes[GIB_RIGHT_LEG].center.x > 0.05f,
               "each leg on its side");
    Test_Check(cut.boxes[GIB_LEFT_ARM].center.x < -0.2f && cut.boxes[GIB_RIGHT_ARM].center.x > 0.2f, "and each arm");
    GibFigure_FreeCut(&cut);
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
            /* A tenth on each side at most for a limb. The torso with its five stumps is a star, whose smallest box the search
             * finds less closely. */
            const float grown = p == GIB_TORSO ? 1.4f : 1.3f;
            if (!(volume < grown * first[p] && volume * grown > first[p])) {
                (void)fprintf(stderr, "part %d takes %.4f where it took %.4f\n", p, (double)volume, (double)first[p]);
            }
            Test_Check(volume < grown * first[p] && volume * grown > first[p], "the heading does not grow the box");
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
    Test_Check(pieces == FIGURE_BONES + (GIB_PARTS - 1) + GIB_PARTS, "the models hold the bones, five stumps and the caps, and no flag");
    GibFigure_FreeCut(&bare);
    GibFigure_FreeCut(&flagged);
    figure.source.drawn = nullptr;
    Test_Check(Gib_Cut(&figure.source, &bare) == MOTECH_ERR_INVALID, "a source says what is drawn");
}

static void check_refusals(void) {
    static GibFigure figure;
    GibCut cut;
    Test_Check(Gib_Cut(nullptr, &cut) == MOTECH_ERR_INVALID, "no source is refused");
    GibFigure_Make(&figure, 0.0f, 0.0f);
    figure.source.sheet = nullptr;
    Test_Check(Gib_Cut(&figure.source, &cut) == MOTECH_ERR_INVALID, "nothing comes apart without a sheet");
    GibFigure_Make(&figure, 0.0f, 0.0f);
    figure.source.bone_count = 3;
    Test_Check(Gib_Cut(&figure.source, &cut) == MOTECH_ERR_FORMAT, "skin on a bone there is not is refused");
}

int main(void) {
    check_smooth();
    check_between_legs();
    check_figure();
    check_boxes();
    check_hidden();
    check_refusals();
    return 0;
}
