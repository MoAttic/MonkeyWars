/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shadows of a split fighter as the game draws it: the real split fighter unit, part draws and contact shadows,
 * with the physics, the level and the renderer faked. Every part is drawn as a body of its own, which the renderer casts a
 * shadow of, and has a contact shadow of its size under Dynamic level lighting.
 */
/* NOLINTNEXTLINE(bugprone-suspicious-include): the test splits a fighter through the static functions of the unit. */
#include "../FIGHTER_FALLEN.c"

#include <stdarg.h>

#include "renderer/r_lights.h"
#include "test_check.h"

/* ---- the level ---- */

Shared_World g_world;
Shared_Game g_gameSettings;
static float s_floor_height;
static bool s_floor_there;

/**
 * Finds the one floor of the test, wherever it is asked for.
 * @param world Not read.
 * @param pos Not read.
 * @return The floor, or NULL when the test took it away.
 */
void *Scene_FindFloorPolygon(Shared_World *world, CVector3 *pos) {
    (void)world;
    (void)pos;
    return s_floor_there ? &s_floor_height : NULL;
}

/**
 * Gives the height of the floor.
 * @param node The floor.
 * @param x Not read.
 * @param z Not read.
 * @return The height in units.
 */
f32 Region_GetPolygonHeight(void *node, f32 x, f32 z) {
    (void)x;
    (void)z;
    return *(float *)node;
}

/**
 * Leaves the light of a part as it is.
 * @param world Not read.
 * @param position Not read.
 * @param out Not written.
 */
void Scene_SampleWorldLighting(Shared_World *world, CVector3 *position, Shared_ParticleLighting *out) {
    (void)world;
    (void)position;
    (void)out;
}

/**
 * Lets the view see everything.
 * @param planes Not read.
 * @param bounds Not read.
 * @return 1.
 */
s32 Visdata_TestBoxAgainstFrustum(void *planes, void *bounds) {
    (void)planes;
    (void)bounds;
    return 1;
}

/* ---- the ragdoll world ---- */

/**
 * Gives the ragdoll world no ground, which the fakes do not read.
 * @param low Not read.
 * @param high Not read.
 * @param out Not written.
 * @return False.
 */
bool Fighter_Ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    (void)low;
    (void)high;
    (void)out;
    return false;
}

static const MoTechBodyId k_first_body = 1;
static MoTechBodyId s_spawned;

/**
 * Plans a split in which every part flies with the same body.
 * @param blow Not read.
 * @param boxes Not read.
 * @param body The body of each part.
 * @param rng Not read.
 * @param out Receives the plan.
 * @return MOTECH_OK.
 */
int Gore_Plan(const GoreBlow *blow, const GibBox boxes[GIB_PARTS], const MoTechBodyDesc *body, MoTechRng *rng,
              GoreThrows *out) {
    (void)blow;
    (void)boxes;
    (void)rng;
    *out = (GoreThrows){.count = GIB_PARTS};
    for (size_t part = 0; part < GIB_PARTS; ++part) {
        out->part[part] = (uint8_t)part;
        out->list[part].body = *body;
    }
    return MOTECH_OK;
}

/**
 * Gives the body of a part.
 * @return A body of 1 kg.
 */
MoTechBodyDesc FighterDolls_PartBody(void) {
    return (MoTechBodyDesc){.mass = 1.0f};
}

/**
 * Gives an empty world, which the fakes do not read.
 * @param dolls Not read.
 * @return The world.
 */
MoTechCharacterWorld FighterDolls_World(const FighterDolls *dolls) {
    (void)dolls;
    return (MoTechCharacterWorld){0};
}

/**
 * Refuses a second ragdoll world. The test brings its own.
 * @param api Not read.
 * @param ground Not read.
 * @param out Not written.
 * @return MOTECH_ERR_INVALID.
 */
int FighterDolls_Create(const MoTechPhysicsApi *api, FighterGround ground, FighterDolls **out) {
    (void)api;
    (void)ground;
    (void)out;
    return MOTECH_ERR_INVALID;
}

/**
 * Gives each part a body number of its own.
 * @param api Not read.
 * @param world Not read.
 * @param thrown Not read.
 * @param out Receives the number.
 * @return MOTECH_OK.
 */
int motech_debris_spawn(const MoTechPhysicsApi *api, MoTechPhysicsWorld *world, const MoTechDebrisThrow *thrown, MoTechBodyId *out) {
    (void)api;
    (void)world;
    (void)thrown;
    *out = k_first_body + s_spawned++;
    return MOTECH_OK;
}

/* ---- the game's drawing, down to the model draw and the soft disc ---- */

int g_geometryViewEffect;
int g_menuModelFillEnabled;
float g_menuModelFillColor[5];
unsigned char g_primitiveColorOverrideEnabled;
unsigned char g_primitiveColorOverrideRed;
unsigned char g_primitiveColorOverrideGreen;
unsigned char g_primitiveColorOverrideBlue;
unsigned char g_primitiveAlphaOverrideEnabled;
unsigned char g_primitiveAlphaOverride;

typedef struct Disc {
    float radius, x, y, z;
    uint8_t alpha;
} Disc;

static uint64_t s_casters[GIB_PARTS * 2];
static size_t s_draws;
static Disc s_discs[GIB_PARTS * 2], s_disc;
static size_t s_disc_count;
static int s_mode;

static Pack_ModelPart s_part;
static const Pack_Model s_model = {.parts = &s_part, .part_count = 1};

/**
 * Registers no model.
 * @param model Not read.
 * @return A handle.
 */
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    (void)model;
    return 1;
}

/**
 * Keeps no model.
 * @param key Not read.
 * @param handle Not read.
 * @param model Not read.
 */
void Geometry_ModelAdopt(uint32_t key, R_ModelHandle handle, Pack_Model *model) {
    (void)key;
    (void)handle;
    (void)model;
}

/**
 * Has no model to drop.
 * @param key Not read.
 */
void Geometry_ModelDrop(uint32_t key) {
    (void)key;
}

/**
 * Gives the one model of the test.
 * @param key Not read.
 * @return The model.
 */
const Pack_Model *Geometry_ModelPack(uint32_t key) {
    (void)key;
    return &s_model;
}

/**
 * Writes a key into a model block.
 * @param pack The block.
 * @param key The key.
 */
void Geometry_ModelBlockWrite(void *pack, uint32_t key) {
    memcpy(pack, &key, sizeof key);
}

/**
 * Reads the key of a model block.
 * @param pack The block.
 * @return The key.
 */
uint32_t Geometry_ModelBlockKey(const void *pack) {
    uint32_t key;
    memcpy(&key, pack, sizeof key);
    return key;
}

/**
 * Opens the one model of the test, whose part belongs to the first sweep.
 * @param key Not read.
 * @param open Receives the model.
 */
void Geometry_ModelOpen(uint32_t key, GeometryOpenModel *open) {
    (void)key;
    *open = (GeometryOpenModel){.pack = &s_model, .sweeps = {1, 1}};
}

/**
 * Notes which body a drawn part casts a shadow for.
 * @param open Not read.
 * @param part Not read.
 * @param draw The draw, with its caster.
 * @return MOTECH_OK.
 */
int Geometry_ModelDrawPart(GeometryOpenModel *open, uint32_t part, const GeometryDraw *draw) {
    (void)open;
    (void)part;
    Test_Check(s_draws < sizeof s_casters / sizeof s_casters[0], "no more draws than parts");
    s_casters[s_draws++] = draw->caster;
    return MOTECH_OK;
}

/**
 * Takes the owner of a pose, which nothing here reads.
 * @param owner Not read.
 */
void Geometry_PoseOwner(const void *owner) {
    (void)owner;
}

/** Has no material keys to forget. */
void Geometry_InvalidateMaterialKeys(void) {
    /* nothing to do */
}

/** Has no texture cache to reset. */
void TextLoad_ResetTextureCache(void) {
    /* nothing to do */
}

/**
 * Gives a view that did not move.
 * @param step Receives no step.
 */
void Geometry_StepGet(float step[3]) {
    step[0] = step[1] = step[2] = 0.0f;
}

/**
 * Takes the step of a view, which nothing here reads.
 * @param step Not read.
 */
void Geometry_StepSet(const float step[3]) {
    (void)step;
}

/**
 * Gives the lighting mode the test set.
 * @return The mode.
 */
int R_LightsMode(void) {
    return s_mode;
}

/**
 * Copies a matrix as it is.
 * @param source The matrix.
 * @param record Receives it.
 */
void GraphU64_PackFixedMatrix(float *source, void *record) {
    memcpy(record, source, 16 * sizeof *source);
}

/**
 * Leaves a vector as long as it is.
 * @param vector Not written.
 * @param longest Not read.
 * @return 0.
 */
s32 Graphu64_LimitVectorLength(void *vector, f32 longest) {
    (void)vector;
    (void)longest;
    return 0;
}

/**
 * Clears a matrix. The test reads the scale and the place alone.
 * @param matrix The matrix.
 * @param yaw Not read.
 */
void BuildYawMatrix(void *matrix, f32 yaw) {
    (void)yaw;
    memset(matrix, 0, 16 * sizeof(f32));
}

/**
 * Notes the size of the disc that is built.
 * @param matrix Not written.
 * @param x The radius of the disc.
 * @param y Not read.
 * @param z Not read.
 */
void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z) {
    (void)matrix;
    (void)y;
    (void)z;
    s_disc.radius = x;
}

/**
 * Notes the place of the disc that is built.
 * @param matrix Not written.
 * @param x Its place along x.
 * @param y Its height.
 * @param z Its place along z.
 */
void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z) {
    (void)matrix;
    s_disc.x = x;
    s_disc.y = y;
    s_disc.z = z;
}

/**
 * Leaves the record as it is.
 * @param matrix Not read.
 * @param record Not written.
 */
void Graphu64_ConvertMatrixToFixed(void *matrix, void *record) {
    (void)matrix;
    (void)record;
}

/**
 * Notes one drawn contact shadow.
 * @param matrix Not read. The size and the place were noted while it was built.
 * @param color The colour with its alpha.
 * @param depth_tested Whether what stands before it hides it.
 */
void Geometry_DrawSoftDisc(const void *matrix, const uint8_t color[4], bool depth_tested) {
    (void)matrix;
    Test_Check(depth_tested, "a shadow in a level hides behind what stands before it");
    Test_Check(s_disc_count < sizeof s_discs / sizeof s_discs[0], "no more shadows than parts");
    s_disc.alpha = color[3];
    s_discs[s_disc_count++] = s_disc;
}

/**
 * Stops the test. No case here expects it.
 * @param format The message, as printf takes it.
 */
void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

/* ---- the test ---- */

/* Half sizes in metres of a torso, a head, two arms and two legs along the axes of their boxes. */
static const MoTechVec3 k_halves[GIB_PARTS] = {{0.25f, 0.35f, 0.15f}, {0.13f, 0.14f, 0.12f}, {0.07f, 0.34f, 0.08f},
                                               {0.07f, 0.34f, 0.08f}, {0.1f, 0.45f, 0.11f},  {0.1f, 0.45f, 0.11f}};

/**
 * Tells whether two lengths are the same within a hundredth.
 * @param a One.
 * @param b The other.
 * @return True when they are.
 */
static bool near_to(float a, float b) {
    return fabsf(a - b) < 1e-2f;
}

/**
 * Splits a fighter the way a death does, with the parts where the states say.
 * @return The split fighter, which the caller frees.
 */
static Gibbed *split_fighter(void) {
    Gibbed *gibbed = calloc(1, sizeof *gibbed);
    Test_Check(gibbed != NULL, "memory for a split fighter");
    s_gibbed[0] = gibbed;
    static GibCut cut;
    for (size_t part = 0; part < GIB_PARTS; ++part)
        cut.boxes[part] = (GibBox){.half = k_halves[part], .rotation = motech_quat_identity(), .drawn = true};
    s_dolls = (FighterDolls *)&s_spawned; /* stands for the world, which the fakes do not read */
    const GoreBlow blow = {0};
    throw_parts(0, &cut, &blow);
    return gibbed;
}

/**
 * Puts every part in a row over height 0 and draws one view.
 * @param gibbed The split fighter.
 * @param turn The turn of every part.
 * @param lift How high the lowest point of each part is, in units.
 * @param resting Whether the parts rest.
 * @param sunk How far they sank.
 */
static void draw_at(Gibbed *gibbed, MoTechQuat turn, float lift, bool resting, float sunk) {
    for (size_t part = 0; part < GIB_PARTS; ++part) {
        const MoTechVec3 up = motech_quat_rotate(motech_quat_inverse(turn), motech_vec3(0.0f, 1.0f, 0.0f));
        const float high = fabsf(up.x) * k_halves[part].x + fabsf(up.y) * k_halves[part].y + fabsf(up.z) * k_halves[part].z;
        const MoTechBodyState state = {.position = {(float)part, high + lift / UNITS, 0.0f}, .rotation = turn,
                                       .resting = resting};
        show_piece(&gibbed->piece[part], &state, sunk);
    }
    s_draws = 0;
    s_disc_count = 0;
    static GameplayCamera view;
    Fighter_DrawFallen(&view);
    ContactShadow_Flush();
}

/**
 * Checks that every part was drawn once and as a body of its own.
 * @param gibbed The split fighter.
 */
static void check_casters(const Gibbed *gibbed) {
    Test_Check(s_draws == GIB_PARTS, "every part is drawn once");
    for (size_t i = 0; i < s_draws; ++i) {
        Test_Check(s_casters[i] == (uint64_t)(uintptr_t)gibbed->piece[i].record, "a part is a body of its own");
        Test_Check(s_casters[i] != 0, "and casts a shadow");
    }
}

/**
 * Draws the parts lying, turned, in the air, on a platform, over no floor and under Original
 * lighting.
 * @return EXIT_SUCCESS. A failed check stops the program.
 */
int main(void) {
    Gibbed *gibbed = split_fighter();
    s_mode = R_LIGHT_MODE_DYNAMIC;
    s_floor_there = true;
    const MoTechQuat upright = motech_quat_identity();

    draw_at(gibbed, upright, 0.0f, true, 0.0f);
    check_casters(gibbed);
    Test_Check(s_disc_count == GIB_PARTS, "every part that lies has a contact shadow");
    uint8_t lying = 0;
    for (size_t i = 0; i < s_disc_count; ++i) {
        const float widest = fmaxf(k_halves[i].x, k_halves[i].z) * UNITS;
        Test_Check(near_to(s_discs[i].radius, widest), "the shadow has the size of its part");
        Test_Check(near_to(s_discs[i].x, (float)i * UNITS) && near_to(s_discs[i].z, 0.0f), "and lies under it");
        Test_Check(near_to(s_discs[i].y, 2.56f), "on the floor");
        lying = s_discs[i].alpha;
    }

    /* A leg that lies on its side covers its length of floor. */
    const float half_turn = 0.70710678f;
    draw_at(gibbed, (MoTechQuat){0.0f, 0.0f, half_turn, half_turn}, 0.0f, true, 0.0f);
    Test_Check(s_disc_count == GIB_PARTS && near_to(s_discs[GIB_LEFT_LEG].radius, k_halves[GIB_LEFT_LEG].y * UNITS),
               "a turned part has the shadow of its turned box");

    draw_at(gibbed, upright, 200.0f, false, 0.0f);
    check_casters(gibbed);
    Test_Check(s_disc_count == GIB_PARTS, "a part in the air shades the floor under it");
    Test_Check(near_to(s_discs[0].y, 2.56f) && s_discs[0].radius < k_halves[0].x * UNITS && s_discs[0].alpha < lying,
               "with a smaller and fainter shadow");

    draw_at(gibbed, upright, 200.0f, true, 0.0f);
    Test_Check(s_disc_count == GIB_PARTS && near_to(s_discs[0].y, 202.56f) && s_discs[0].alpha == lying,
               "a part that rests on a platform shades the platform");

    s_floor_there = false;
    draw_at(gibbed, upright, 0.0f, false, 0.0f);
    Test_Check(s_disc_count == 0, "a part in the air over no floor has no contact shadow");
    draw_at(gibbed, upright, 0.0f, true, 0.1f);
    Test_Check(s_disc_count == 0, "a part that sinks rests on nothing");

    s_floor_there = true;
    s_mode = R_LIGHT_MODE_AUTHENTIC;
    draw_at(gibbed, upright, 0.0f, true, 0.0f);
    check_casters(gibbed);
    Test_Check(s_disc_count == 0, "Original lighting draws no contact shadow");

    free(gibbed);
    return EXIT_SUCCESS;
}
