/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shadows of a split fighter as the game draws it: the real split fighter unit, part draws and contact shadows,
 * with the physics, the level and the renderer faked. Every part is drawn as a body of its own, which the renderer casts a
 * shadow of, and has a contact shadow of its size under Dynamic level lighting.
 */
#include "../FIGHTER_FALLEN.c"

#include <stdarg.h>

#include "renderer/r_lights.h"
#include "test_check.h"

/* ---- the level ---- */

Shared_World g_world;
Shared_Game g_gameSettings;
static float s_floor_height;
static bool s_floor_there;

void *Scene_FindFloorPolygon(Shared_World *world, CVector3 *pos) {
    (void)world;
    (void)pos;
    return s_floor_there ? &s_floor_height : NULL;
}

f32 Region_GetPolygonHeight(void *node, f32 x, f32 z) {
    (void)x;
    (void)z;
    return *(float *)node;
}

void Scene_SampleWorldLighting(Shared_World *world, CVector3 *position, Shared_ParticleLighting *out) {
    (void)world;
    (void)position;
    (void)out;
}

s32 Visdata_TestBoxAgainstFrustum(void *planes, void *bounds) {
    (void)planes;
    (void)bounds;
    return 1;
}

/* ---- the ragdoll world ---- */

bool Fighter_Ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    (void)low;
    (void)high;
    (void)out;
    return false;
}

static const MoTechBodyId k_first_body = 1;
static MoTechBodyId s_spawned;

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

MoTechBodyDesc FighterDolls_PartBody(void) { return (MoTechBodyDesc){.mass = 1.0f}; }

MoTechCharacterWorld FighterDolls_World(const FighterDolls *dolls) {
    (void)dolls;
    return (MoTechCharacterWorld){0};
}

int FighterDolls_Create(const MoTechPhysicsApi *api, FighterGround ground, FighterDolls **out) {
    (void)api;
    (void)ground;
    (void)out;
    return MOTECH_ERR_INVALID;
}

int motech_gib_spawn(const MoTechPhysicsApi *api, MoTechPhysicsWorld *world, const MoTechGibThrow *gib, MoTechBodyId *out) {
    (void)api;
    (void)world;
    (void)gib;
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

void Geometry_ModelAdopt(uint32_t key, Pack_Model *model) {
    (void)key;
    (void)model;
}

void Geometry_ModelDrop(uint32_t key) { (void)key; }

const Pack_Model *Geometry_ModelPack(uint32_t key) {
    (void)key;
    return &s_model;
}

void Geometry_ModelBlockWrite(void *pack, uint32_t key) { memcpy(pack, &key, sizeof key); }

uint32_t Geometry_ModelBlockKey(const void *pack) {
    uint32_t key;
    memcpy(&key, pack, sizeof key);
    return key;
}

int Geometry_ModelDrawPart(uint32_t key, uint32_t part, const GeometryDraw *draw) {
    (void)key;
    (void)part;
    Test_Check(s_draws < GIB_PARTS * 2, "no more draws than parts");
    s_casters[s_draws++] = draw->caster;
    return MOTECH_OK;
}

void Geometry_PoseOwner(const void *owner) { (void)owner; }
void Geometry_InvalidateMaterialKeys(void) {}
void TextLoad_ResetTextureCache(void) {}
void Geometry_StepGet(float step[3]) { step[0] = step[1] = step[2] = 0.0f; }
void Geometry_StepSet(const float step[3]) { (void)step; }

int R_LightsMode(void) { return s_mode; }

void GraphU64_PackFixedMatrix(float *source, void *record) { memcpy(record, source, 16 * sizeof *source); }

s32 Graphu64_LimitVectorLength(void *vector, f32 longest) {
    (void)vector;
    (void)longest;
    return 0;
}

void BuildYawMatrix(void *matrix, f32 yaw) {
    (void)yaw;
    memset(matrix, 0, 16 * sizeof(f32));
}

void ScaleMatrixLocal(void *matrix, f32 x, f32 y, f32 z) {
    (void)matrix;
    (void)y;
    (void)z;
    s_disc.radius = x;
}

void TranslateMatrix(void *matrix, f32 x, f32 y, f32 z) {
    (void)matrix;
    s_disc.x = x;
    s_disc.y = y;
    s_disc.z = z;
}

void Graphu64_ConvertMatrixToFixed(void *matrix, void *record) {
    (void)matrix;
    (void)record;
}

void Geometry_DrawSoftDisc(const void *matrix, const uint8_t color[4], bool depth_tested) {
    (void)matrix;
    Test_Check(depth_tested, "a shadow in a level hides behind what stands before it");
    Test_Check(s_disc_count < GIB_PARTS * 2, "no more shadows than parts");
    s_disc.alpha = color[3];
    s_discs[s_disc_count++] = s_disc;
}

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

static bool near_to(float a, float b) { return fabsf(a - b) < 1e-2f; }

/* A fighter split the way a death splits it, with the parts where the states say. */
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

/* Puts every part with its lowest point lift units over height 0, in a row, and draws one view. */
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

static void check_casters(const Gibbed *gibbed) {
    Test_Check(s_draws == GIB_PARTS, "every part is drawn once");
    for (size_t i = 0; i < s_draws; ++i) {
        Test_Check(s_casters[i] == (uint64_t)(uintptr_t)gibbed->piece[i].record, "a part is a body of its own");
        Test_Check(s_casters[i] != 0, "and casts a shadow");
    }
}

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
