/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Unit test of the index of the model registry: each of many adopted models is found by its key while the index
 * grows, a key nobody registered is not held, and a release empties the registry so the same keys can name other models.
 * A model a menu or a notice owns is drawn as a preview, and one of the world is not. The renderer and the pack are faked seams.
 */
#include <setjmp.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>

#include "assets/pack_model.h"
#include "CAMERA/CAMERA_VIEW.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "PORT/GAME_FAIL.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "qcommon/com_rng.h"
#include "renderer/r_interp.h"
#include "renderer/r_model.h"
#include "test_check.h"

enum { MODELS = 1000, MOST_PARTS = 6000 };

static jmp_buf s_stop;
static uint32_t s_registered;
static uint32_t s_released;
static uint32_t s_freed;

/**
 * The fatal seam: control returns to the test that expects the stop.
 *
 * @param format Text of the stop, not read.
 */
_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(s_stop, 1);
}

/**
 * The renderer seam: takes every model.
 *
 * @param model Model, not read.
 * @return A handle of its own for each model.
 */
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    (void)model;
    return ++s_registered;
}

/**
 * The renderer seam: counts the released models.
 *
 * @param model Handle, not read.
 */
void R_ModelRelease(R_ModelHandle model) {
    (void)model;
    ++s_released;
}

/**
 * The renderer seam: remembers no image.
 */
void R_ModelImagesForget(void) {}

/**
 * The pack seam: counts the freed models.
 *
 * @param model Model, not read.
 */
void Pack_ModelFree(Pack_Model *model) {
    (void)model;
    ++s_freed;
}

/**
 * Gives the key of a test model. Neighbours differ by a power of two, as the offsets the cartridge keys come from do.
 *
 * @param number Number of the model.
 * @return Its key.
 */
static uint32_t key_of(uint32_t number) { return GEOMETRY_PACK_KEY + number * 128u; }

/** The one triangle of each part that has indices. */
static R_Vertex s_corners[3] = {{.position = {1, 0, 0}}, {.position = {0, 1, 0}}, {.position = {0, 0, 1}}};
static uint16_t s_order[3] = {0, 1, 2};

/**
 * Adopts the test models, each told apart by its number of parts.
 *
 * @param parts Number of parts of the first model.
 */
static void adopt_all(uint32_t parts) {
    static Pack_ModelPart plain[MOST_PARTS];
    for (uint32_t i = 0; i < MODELS; ++i) {
        Test_Check(parts + i <= MOST_PARTS, "the test has the parts of its models");
        Pack_Model model = {.parts = plain, .part_count = parts + i, .material_count = 1};
        Geometry_ModelAdopt(key_of(i), R_ModelRegister(&model), &model);
    }
}

/**
 * Checks that every key finds its own model and that the keys between them find none.
 *
 * @param parts Number of parts of the first model.
 */
static void check_all(uint32_t parts) {
    for (uint32_t i = 0; i < MODELS; ++i) {
        Test_Check(Geometry_ModelHeld(key_of(i)) && Geometry_ModelPartCount(key_of(i)) == parts + i,
                   "a key finds its own model");
        Test_Check(!Geometry_ModelHeld(key_of(i) + 1u), "a key nobody registered is not held");
    }
}

int g_geometryFogEffectEnabled;
uint32_t g_gameLoopFrameCount;
R_ModelState g_selectPreviewState;
Shared_ParticleLighting g_playerModelLighting[4];
u8 g_sceneLightDirection[8];
static R_ModelState s_drawn;

/** The camera seam: no view is active. */
const CameraViewState *Camera_ActiveViewState(void) { return nullptr; }

static GeometryTint s_tint;
static uint32_t s_poses;

/** The colour seam: the tint the test set. */
void Geometry_TintCurrent(GeometryTint *tint) { *tint = s_tint; }

/** The random seam: no draw of the test flickers. */
MoTechRng *Com_RngLocal(Com_RngModule module) {
    (void)module;
    return nullptr;
}

/** The pose seam: counts the poses. */
void R_InterpGlobalRecord(uint64_t owner, uint32_t kind, uint32_t sub, uint64_t tag, uintptr_t addr,
                          const float matrix[16], uint32_t flags) {
    (void)owner, (void)kind, (void)sub, (void)tag, (void)addr, (void)matrix, (void)flags;
    ++s_poses;
}

/** The pose seam: keeps no held pose. */
void R_InterpGlobalRecordHeld(uint64_t owner, uint32_t sub, uint64_t tag, const float eye[16], const float matrix[16]) {
    (void)owner, (void)sub, (void)tag, (void)eye, (void)matrix;
}

/** The pose seam: nothing was cut. */
bool R_InterpGlobalOwnerCut(uint64_t owner) {
    (void)owner;
    return false;
}

/** The pose seam: takes no cut. */
void R_InterpGlobalCutOwner(uint64_t owner) { (void)owner; }

void Graphu64_UnpackFixedMatrix(float *matrix, void *record);
/** The matrix seam: every record holds the identity. */
void Graphu64_UnpackFixedMatrix(float *matrix, void *record) {
    (void)record;
    for (int i = 0; i < 16; ++i)
        matrix[i] = i % 5 == 0 ? 1.0f : 0.0f;
}

/** The renderer seam: keeps the state of the last draw. */
int R_ModelDraw(R_ModelHandle model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                const R_ModelState *state) {
    (void)model, (void)part, (void)bones, (void)bone_count;
    s_drawn = *state;
    return MOTECH_OK;
}

/**
 * Opens a model and draws its first part.
 *
 * @param key Key of the model.
 * @param draw The draw.
 * @return What the draw gave.
 */
static int draw_part(uint32_t key, const GeometryDraw *draw) {
    GeometryOpenModel model;
    Geometry_ModelOpen(key, &model);
    return Geometry_ModelDrawPart(&model, 0, draw);
}

/**
 * Checks that an open model knows its sweeps and publishes each bone once for all its parts.
 */
static void check_open(void) {
    enum { BONES = 5, PARTS = 3 };
    static R_MaterialDef material;
    static Pack_ModelPart parts[PARTS] = {{.index_count = 3}, {.flags = GEOMETRY_PART_TRANSLUCENT}, {.index_count = 3}};
    static const uint8_t records[BONES][64], light[24];
    static const GeometryLook look = {0};
    static int thing;
    Pack_Model model = {.vertices = s_corners, .vertex_count = 3, .indices = s_order, .index_count = 3,
                        .parts = parts, .part_count = PARTS, .materials = &material, .material_count = 1, .bone_count = BONES};
    const uint32_t key = key_of(MODELS + 2u);
    Geometry_ModelAdopt(key, R_ModelRegister(&model), &model);
    GeometryOpenModel open;
    Geometry_ModelOpen(key, &open);
    Test_Check(open.sweeps[0] == 5 && open.sweeps[1] == 1, "a solid draw has its translucent part among the opaque ones");
    const GeometryDraw draw = {.matrix = records, .bones = true, .lights = light, .look = &look};
    Geometry_PoseOwner(&thing);
    s_poses = 0;
    for (uint32_t part = 0; part < PARTS; ++part)
        Test_Check(Geometry_ModelDrawPart(&open, part, &draw) == MOTECH_OK, "a part draws");
    Test_Check(s_poses == BONES, "the parts of one draw publish each bone once");
    Geometry_ModelOpen(key, &open);
    Test_Check(Geometry_ModelDrawPart(&open, 0, &draw) == MOTECH_OK && s_poses == 2 * BONES, "the next draw publishes them again");
    Geometry_PoseOwner(nullptr);
    Geometry_ModelsRelease();
}

/**
 * Checks that the stamp of the look moves with what a look is made of and with nothing else.
 */
static void check_stamp(void) {
    const uint32_t first = Geometry_LookStamp();
    Test_Check(first != 0 && Geometry_LookStamp() == first, "the same moment has the same stamp");
    s_tint.fill = GEOMETRY_FILL_FADE;
    s_tint.fill_color[3] = 128.0f;
    Test_Check(Geometry_LookStamp() == first, "the fill and its alpha are named by the caller");
    s_tint.monochrome = true;
    const uint32_t blue = Geometry_LookStamp();
    Test_Check(blue != first, "the monochrome view is another look");
    g_sceneLightDirection[1] = 7;
    Test_Check(Geometry_LookStamp() != blue, "so is another light of the level");
    s_tint = (GeometryTint){0};
    g_sceneLightDirection[1] = 0;
}

/**
 * Draws one part under each kind of owner and reads what the renderer got.
 */
static void check_owners(void) {
    static R_MaterialDef material;
    static Pack_ModelPart part = {.index_count = 3};
    static const uint8_t record[64], light[24];
    static const GeometryLook look = {0};
    static int thing;
    Pack_Model model = {.vertices = s_corners, .vertex_count = 3, .indices = s_order, .index_count = 3,
                        .parts = &part, .part_count = 1, .materials = &material, .material_count = 1};
    const uint32_t key = key_of(MODELS + 1u);
    Geometry_ModelAdopt(key, R_ModelRegister(&model), &model);
    const GeometryDraw draw = {.matrix = record, .lights = light, .look = &look, .caster = 5};
    Test_Check(draw_part(key, &draw) == MOTECH_OK && s_drawn.owner == 0 && !s_drawn.preview &&
                   s_drawn.caster == 5,
               "a draw of nobody is one of the world");
    Geometry_PoseOwner(&thing);
    Test_Check(draw_part(key, &draw) == MOTECH_OK && s_drawn.owner != 0 && !s_drawn.preview,
               "so is one of a thing in the level");
    const uint64_t owner = s_drawn.owner;
    Geometry_PreviewOwner(&thing);
    Test_Check(draw_part(key, &draw) == MOTECH_OK && s_drawn.owner == owner && s_drawn.preview &&
                   !s_drawn.overlay && s_drawn.caster == (uint64_t)(uintptr_t)&thing,
               "a model of a menu or a notice takes none of the level's light, and all its parts are one body");
    Geometry_PreviewOwner(nullptr);
    Test_Check(draw_part(key, &draw) == MOTECH_OK && s_drawn.owner == 0 && !s_drawn.preview,
               "and it ends with its owner");
    Geometry_PreviewOwner(&thing);
    Geometry_PoseOwner(&thing);
    Test_Check(draw_part(key, &draw) == MOTECH_OK && !s_drawn.preview, "a thing of the level ends it too");
    Geometry_PoseOwner(nullptr);
    /* A thing with no pose of its own glides by its step. The poses of an owner hold its motion already. */
    static const float walk[3] = {3.0f, 0.0f, -4.0f};
    Geometry_StepSet(walk);
    Test_Check(draw_part(key, &draw) == MOTECH_OK && s_drawn.step[0] == 3.0f && s_drawn.step[2] == -4.0f,
               "a draw takes the step of its thing");
    Geometry_PoseOwner(&thing);
    Test_Check(draw_part(key, &draw) == MOTECH_OK && s_drawn.step[0] == 0.0f, "an owned draw takes none");
    Geometry_PoseOwner(nullptr);
    Geometry_StepSet(nullptr);
    Test_Check(draw_part(key, &draw) == MOTECH_OK && s_drawn.step[0] == 0.0f, "and it ends");
    Geometry_ModelsRelease();
}

/**
 * Runs the checks.
 *
 * @return 0 when every check passed. A failed check exits with a failure status.
 */
int main(void) {
    Test_Check(!Geometry_ModelHeld(key_of(0)), "an empty registry holds nothing");
    adopt_all(1);
    check_all(1);
    if (setjmp(s_stop) == 0) {
        (void)Geometry_ModelPack(key_of(MODELS));
        Test_Check(false, "a model nobody loaded stops the game");
    }
    Geometry_ModelsRelease();
    Test_Check(s_released == MODELS && s_freed == MODELS, "a release gives every model back");
    Test_Check(!Geometry_ModelHeld(key_of(0)), "and empties the registry");
    adopt_all(5000);
    check_all(5000);
    Geometry_ModelsRelease();
    check_owners();
    check_open();
    check_stamp();
    return 0;
}
