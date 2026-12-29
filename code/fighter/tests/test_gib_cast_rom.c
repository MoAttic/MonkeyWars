/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The gib sheet of every base character against its mesh in every cartridge edition (a slice test: it reads the ROMs).
 *   test_gib_cast_rom <dir holding baserom.<id>.z64>
 * With an empty directory the test skips (exit 77). Each model is decoded as the importer decodes it. A sheet has to fit: five parts
 * with skin, one cut each and nothing past its bounds. Then the fighter comes apart as it stands and in bent poses, and its parts
 * have no hole that the model has not. On the US and the German cartridge the parts also fall and lie flat. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fighter/gib_cast.h"
#include "gib_fall.h"
#include "motech_jolt.h"
#include "packaging/native/inst_model.h"

typedef struct Edition {
    const char *id;
    long begin;
    size_t size;
    size_t cast, raptor; /* the objects that hold them */
    bool falls;          /* its parts fall too. The meshes of the others are the same but for the German ones */
} Edition;
/* The world slice of each cartridge. The German one numbers its objects anew. */
static const Edition EDITIONS[] = {{"us", 0x50f768, 2691968, 174, 176, false},
                                   {"us-rev1", 0x50f768, 2691968, 174, 176, true},
                                   {"eu", 0x50f768, 2691992, 174, 176, false},
                                   {"eu-x", 0x5148a8, 2691976, 174, 176, false},
                                   {"de", 0x510024, 2681176, 78, 77, true}};
enum { FIGHTERS = GIB_CAST_BODIES + 1, POSES = 6 };
static const char *const NAMES[FIGHTERS] = {
    "Oblivion Spawn",   "Turok",       "Adon",     "Mantid Drone", "Campaigner", "Fireborn", "Mantid Soldier", "Lord of the Dead", "Elite Guard",
    "Guardian",         "Juggernaut",  "Bastille", "Syra",         "Symbiont",   "Tal Set",  "Character 15",   "Raptor"};
static constexpr float DRAWN_SCALE = 0.45f; /* world units in a unit of the model, about 1.85 metres tall */

/* One fighter as the test decoded it. */
typedef struct Cast {
    Pack_Model model;
    bool *drawn;
    GibSheet sheet;
    float standing[GIB_RAPTOR_JOINTS][16];
    uint32_t joints;
} Cast;

/* The parts that a dead fighter never shows: a shield, a flag and a glow. */
static bool shows(uint32_t mode) {
    const uint32_t group = mode & 0x38u;
    return group != 0x38u && group != 0x30u && group != 0x10u;
}

static void load_cast(const uint8_t *world, const Edition *edition, int row, Cast *out) {
    *out = (Cast){0};
    const bool raptor = row == GIB_CAST_BODIES;
    GibWho who = {.joints = raptor ? GIB_RAPTOR_JOINTS : GIB_CAST_JOINTS, .body = raptor ? 0 : row};
    uint8_t *glb = nullptr;
    size_t glb_size = 0;
    const size_t object = raptor ? edition->raptor : edition->cast;
    const int built = inst_model_build_variant(world, edition->size, object, (size_t)who.body, &glb, &glb_size);
    Test_Check(built == 0, "the model decodes");
    Test_Check(Pack_ModelLoadBytes(glb, glb_size, NAMES[row], &out->model) == MOTECH_OK, "and loads");
    free(glb);
    out->joints = who.joints;
    who.triangles = out->model.index_count / 3;
    Test_Check(out->model.bone_count == who.joints && out->model.vertex_bones != nullptr, "on the skeleton of its sheet");
    Test_Check(GibCast_Sheet(&who, &out->sheet, out->standing), "it has a sheet");
    out->drawn = calloc(out->model.part_count, sizeof *out->drawn);
    Test_Check(out->drawn != nullptr, "memory");
    for (uint32_t p = 0; p < out->model.part_count; ++p) {
        out->drawn[p] = shows(out->model.parts[p].mode);
    }
}

static void free_cast(Cast *cast) {
    free(cast->drawn);
    Pack_ModelFree(&cast->model);
}

/* The sheet fits the skin that is drawn. */
static bool fits(const Cast *cast, int row, const char *edition) {
    const Pack_Model *model = &cast->model;
    MoTechVec3 *places = calloc(model->vertex_count, sizeof *places);
    uint16_t *corners = calloc(model->index_count, sizeof *corners);
    Test_Check(places != nullptr && corners != nullptr, "memory");
    for (uint32_t v = 0; v < model->vertex_count; ++v) {
        places[v] = Pack_GibPlace(cast->standing[model->vertex_bones[v]], model->vertices[v].position);
    }
    uint32_t count = 0;
    for (uint32_t p = 0; p < model->part_count; ++p) {
        for (uint32_t i = 0; cast->drawn[p] && i < model->parts[p].index_count; ++i) {
            corners[count++] = model->indices[model->parts[p].first_index + i];
        }
    }
    const GibStand stand = {places, model->vertex_bones, model->vertex_count, corners, count};
    GibPartName part = GIB_TORSO;
    GibFault fault = GIB_SOUND;
    Test_Check(Pack_GibCheck(&stand, &cast->sheet, &part, &fault) == MOTECH_OK, "the skin is looked at");
    if (fault != GIB_SOUND) {
        (void)fprintf(stderr, "%s: %s: part %d has fault %d\n", edition, NAMES[row], (int)part, (int)fault);
    }
    free(places);
    free(corners);
    return fault == GIB_SOUND;
}

/* An edge of a surface from one place to another. */
typedef struct Edge {
    float from[3], to[3];
} Edge;

static int place_order(const float a[3], const float b[3]) {
    for (int i = 0; i < 3; ++i) {
        if (a[i] != b[i]) {
            return a[i] < b[i] ? -1 : 1;
        }
    }
    return 0;
}

static int edge_order(const void *a, const void *b) {
    const Edge *x = a, *y = b;
    const int first = place_order(x->from, y->from);
    return first != 0 ? first : place_order(x->to, y->to);
}

/* The room a surface closes in, positive for one that is seen from outside. Its place is near the middle of it. */
static float volume_in(const Pack_Model *model) {
    float six = 0.0f;
    for (uint32_t i = 0; i + 2 < model->index_count; i += 3) {
        MoTechVec3 at[3];
        for (uint32_t k = 0; k < 3; ++k) {
            memcpy(&at[k], model->vertices[model->indices[i + k]].position, sizeof at[k]);
        }
        six += motech_vec3_dot(at[0], motech_vec3_cross(at[1], at[2]));
    }
    return six / 6.0f;
}

/* Counts the edges of the shown triangles whose other side no triangle has: the rim of a hole. */
static uint32_t open_edges(const Pack_Model *model, const bool *drawn) {
    Edge *edges = calloc(model->index_count, sizeof *edges), *back = calloc(model->index_count, sizeof *back);
    Test_Check(edges != nullptr && back != nullptr, "memory");
    uint32_t count = 0, open = 0;
    for (uint32_t p = 0; p < model->part_count; ++p) {
        const Pack_ModelPart *part = &model->parts[p];
        for (uint32_t i = 0; (drawn == nullptr || drawn[p]) && i < part->index_count; ++i) {
            const uint32_t next = i % 3 == 2 ? i - 2 : i + 1;
            const uint16_t a = model->indices[part->first_index + i], b = model->indices[part->first_index + next];
            for (int k = 0; k < 3; ++k) {
                edges[count].from[k] = back[count].to[k] = model->vertices[a].position[k] + 0.0f;
                edges[count].to[k] = back[count].from[k] = model->vertices[b].position[k] + 0.0f;
            }
            count += place_order(edges[count].from, edges[count].to) != 0;
        }
    }
    qsort(edges, count, sizeof *edges, edge_order);
    qsort(back, count, sizeof *back, edge_order);
    for (uint32_t e = 0, b = 0; e < count; ++e) {
        while (b < count && edge_order(&back[b], &edges[e]) < 0) {
            ++b;
        }
        const bool met = b < count && edge_order(&back[b], &edges[e]) == 0;
        open += !met;
        b += met;
    }
    free(edges);
    free(back);
    return open;
}

/* The model with every vertex where the pose puts it, so its edges count as those of the parts do. */
static uint32_t open_in_pose(const Cast *cast, float (*posed)[16]) {
    Pack_Model moved = cast->model;
    moved.vertices = calloc(moved.vertex_count, sizeof *moved.vertices);
    Test_Check(moved.vertices != nullptr, "memory");
    for (uint32_t v = 0; v < moved.vertex_count; ++v) {
        const MoTechVec3 at = Pack_GibPlace(posed[moved.vertex_bones[v]], cast->model.vertices[v].position);
        memcpy(moved.vertices[v].position, &at, sizeof at);
    }
    const uint32_t open = open_edges(&moved, cast->drawn);
    free(moved.vertices);
    return open;
}

/* A pose over the floor: every joint turned a little about its own place by the numbers of a generator, none in pose 0. */
static void bend(const Cast *cast, int pose, float (*posed)[16]) {
    MoTechRng rng;
    motech_rng_seed(&rng, 7, (uint64_t)pose);
    for (uint32_t j = 0; j < cast->joints; ++j) {
        const float reach = pose == 0 ? 0.0f : 0.6f;
        const MoTechQuat turn = motech_quat_normalize(
            motech_quat(reach * motech_rng_centered_f32(&rng), reach * motech_rng_centered_f32(&rng), reach * motech_rng_centered_f32(&rng), 1.0f));
        for (size_t axis = 0; axis < 3; ++axis) {
            const float *own = &cast->standing[j][axis * 4];
            const MoTechVec3 way = motech_vec3_scale(motech_quat_rotate(turn, motech_vec3(own[0], own[1], own[2])), DRAWN_SCALE);
            memcpy(&posed[j][axis * 4], &way, sizeof way);
            posed[j][axis * 4 + 3] = 0.0f;
        }
        for (size_t k = 0; k < 3; ++k) {
            posed[j][12 + k] = cast->standing[j][12 + k] * DRAWN_SCALE;
        }
        posed[j][13] += 110.0f;
        posed[j][15] = 1.0f;
    }
}

static void lie_down(const MoTechPhysicsApi *api, const GibCut *cut, int row) {
    static const GoreReaction ways[] = {GORE_ALONG, GORE_BLAST};
    float over = 0.0f, under = 0.0f;
    for (size_t w = 0; w < sizeof ways / sizeof ways[0]; ++w) {
        const GoreBlow blow = {ways[w], {0.3f, 0.0f, 1.0f}, {0.5f, 0.3f, -1.0f}, 6.0f};
        const MoTechBodyDesc body = FighterDolls_PartBody();
        MoTechRng rng;
        motech_rng_seed(&rng, 1, (uint64_t)row);
        GoreThrows throws;
        Test_Check(Gore_Plan(&blow, cut->boxes, &body, &rng, &throws) == MOTECH_OK, "its parts are thrown");
        const GibFall fall = GibFall_Run(api, cut, &throws);
        Test_Check(fall.resting && fall.flat > FALL_FLAT, "each part of it comes to lie flat on a side");
        Test_Check(fall.over < FALL_FLUSH && fall.under > -FALL_FLUSH, "with its skin on the floor");
        over = fmaxf(over, fall.over);
        under = fminf(under, fall.under);
    }
    (void)printf(", lies %.1f mm over to %.1f mm in the floor", (double)(over * 1000.0f), (double)(-under * 1000.0f));
}

static void comes_apart(const MoTechPhysicsApi *api, const Cast *cast, int row, const char *edition) {
    static float posed[GIB_RAPTOR_JOINTS][16];
    uint32_t worst = 0, whole = 0;
    (void)printf("%s: %s:", edition, NAMES[row]);
    for (int pose = 0; pose < POSES; ++pose) {
        bend(cast, pose, posed);
        const GibSource source = {.model = &cast->model,
                                  .drawn = cast->drawn,
                                  .posed = (const float (*)[16])posed,
                                  .standing = cast->standing,
                                  .bone_count = cast->joints,
                                  .units = FIGURE_UNITS,
                                  .sheet = &cast->sheet,
                                  .color = {0.45f, 0.02f, 0.02f}};
        GibCut cut;
        Test_Check(Gib_Cut(&source, &cut) == MOTECH_OK, "it comes apart");
        uint32_t open = 0;
        for (int p = 0; p < GIB_PARTS; ++p) {
            const Pack_Model *part = &cut.models[p];
            Test_Check(cut.boxes[p].drawn && part->parts[part->part_count - 1].material == part->material_count - 1,
                       "into six parts with a cap each");
            open += open_edges(part, nullptr);
            Test_Check(pose != 0 || volume_in(part) > 0.0f, "the skin and the caps face outward"); /* a bent skin folds through itself */
            if (pose == 0) {
                (void)printf(" %u", part->index_count / 3);
            }
        }
        const uint32_t model_open = open_in_pose(cast, posed);
        worst = open > worst ? open : worst;
        whole = model_open > whole ? model_open : whole;
        Test_Check(open <= 2 * model_open, "and no cut leaves a hole");
        if (pose == 0 && api != nullptr) {
            lie_down(api, &cut, row);
        }
        GibFigure_FreeCut(&cut);
    }
    (void)printf(", open edges %u of the model and %u of the parts\n", whole, worst);
}

/* Reads one cartridge. False when it is not there. */
static bool run(const char *folder, const Edition *edition, const MoTechPhysicsApi *physics) {
    const MoTechPhysicsApi *api = edition->falls ? physics : nullptr;
    char path[1024];
    const int length = snprintf(path, sizeof path, "%s/baserom.%s.z64", folder, edition->id);
    Test_Check(length > 0 && (size_t)length < sizeof path, "the path fits");
    FILE *file = fopen(path, "rb");
    if (file == nullptr) {
        return false;
    }
    uint8_t *world = malloc(edition->size);
    Test_Check(world != nullptr && fseek(file, edition->begin, SEEK_SET) == 0 && fread(world, 1, edition->size, file) == edition->size,
               "the cartridge reads");
    Test_Check(fclose(file) == 0, "and closes");
    int sound = 0;
    for (int row = 0; row < FIGHTERS; ++row) {
        Cast cast;
        load_cast(world, edition, row, &cast);
        if (fits(&cast, row, edition->id)) {
            comes_apart(api, &cast, row, edition->id);
            ++sound;
        }
        free_cast(&cast);
    }
    free(world);
    Test_Check(sound == FIGHTERS, "every sheet fits its fighter");
    return true;
}

int main(int argc, char **argv) {
    if (argc < 2 || argv[1][0] == '\0') {
        (void)puts("gib_cast_rom: no ROM directory, skipped");
        return 77;
    }
    MoTechJolt *jolt = nullptr;
    Test_Check(motech_jolt_create(&jolt) == MOTECH_OK, "the physics plugin");
    int read = 0;
    for (size_t i = 0; i < sizeof EDITIONS / sizeof EDITIONS[0]; ++i) {
        read += run(argv[1], &EDITIONS[i], motech_jolt_api(jolt));
    }
    motech_jolt_destroy(jolt);
    if (read == 0) {
        (void)puts("gib_cast_rom: no ROM found, skipped");
        return 77;
    }
    Test_Check(read == (int)(sizeof EDITIONS / sizeof EDITIONS[0]), "all editions are there");
    return 0;
}
