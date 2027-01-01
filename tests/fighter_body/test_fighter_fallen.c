/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bodies of the dead: the real glue, the real push table and the real physics over a fake cartridge model of four
 * bones, a root between the feet that shows nothing, a hip on it, a chest over that and one leg under it. World units are hundredths of a metre. */
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/BOX_CONTACT.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/WORLD.H"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/GAME_OPTIONS.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"
#include "fighter/doll_skeleton.h"
#include "fighter/gib_cast.h"
#include "fighter/gib_split.h"
#include "particle/PARTICLE_SPAWNEFFECTGROUP.H"
#include "motech/status.h"
#include "motech_jolt.h"
#include "renderer/r_interp.h"
#include "test_check.h"
#include "match_roles.h"

double g_tickSeconds = 1.0 / 30.0;
enum { ROOT, HIP, CHEST, LEG, BONES };
enum { SHOWN = BONES - 1, PLAYERS = 3, MODEL_KEY = 77, LOOK = 5, PLAYER_BITS = 0x300000, FRAG_TAG = 999, GIB = 998 };

Shared_World g_world;
GameSession g_gameSession;
Shared_Game g_gameSettings;
static Shared_PlayerSettingsRecord *const s_records = g_gameSettings.playerSettings;
int g_fragTagModelId = FRAG_TAG;
s32 g_playerSpecialModelIds[3] = {-1, GIB, -1};

static SharedPlayer s_players[PLAYERS];
static float s_bones[PLAYERS][BONES][16];
static int s_ragdoll = 1, s_fade = 600;
static bool s_model_held = true;
static int s_gibs = 1; /* ORIGINAL, so the bodies stay whole unless a test asks */
static int s_adopted, s_dropped, s_gib_sounds, s_part_draws;
static bool s_part_held[GIB_PARTS * 16];
static bool s_censored;
static int s_blood = 1, s_spatters;

/* The blood of the test: where each splash and jet came from, in metres, and each mark it left. */
enum { BLOOD_MOST = 512, KIND_SPLASH = 31, KIND_JET = 138 };
typedef struct Spray {
    int kind;
    int flags;
    MoTechVec3 place;
} Spray;
typedef struct Mark {
    MoTechVec3 place, normal;
    float scale;
    R_DecalKind kind;
    float alpha;
} Mark;
static Spray s_sprays[BLOOD_MOST];
static Mark s_marks[BLOOD_MOST];
static int s_spray_count, s_mark_count;
struct RibbonWorld g_actorParticleScene;
bool Fx_LayMark(RibbonWorld *scene, CVector3 position, CVector3 normal, R_DecalKind kind, float scale, const float color[4]) {
    Test_Check(scene == &g_actorParticleScene && s_mark_count < BLOOD_MOST, "a mark in the scene");
    Test_Check(kind == R_DECAL_BLOOD || kind == R_DECAL_OIL, "of blood or of oil");
    Mark *mark = &s_marks[s_mark_count++];
    mark->place = motech_vec3(position.x / 100, position.y / 100, position.z / 100);
    mark->normal = motech_vec3(normal.x, normal.y, normal.z);
    mark->scale = scale;
    mark->kind = kind;
    mark->alpha = color[3];
    return true;
}
void Fx_SpatterBlood(RibbonWorld *scene, CVector3 place, CVector3 way, bool oil) {
    (void)place, (void)oil;
    Test_Check(scene == &g_actorParticleScene && isfinite(way.x) && isfinite(way.y) && isfinite(way.z), "along the shot");
    s_spatters++;
}
static int sprays_of(int kind) {
    int count = 0;
    for (int i = 0; i < s_spray_count; i++)
        count += s_sprays[i].kind == kind;
    return count;
}
/* The skin of each part as the renderer took it, and the lowest place the last pass drew of any, in metres. */
enum { SKIN_MOST = 256, HIDDEN_MODE = 0x30 };
static MoTechVec3 s_skin[GIB_PARTS * 16][SKIN_MOST];
static uint32_t s_skin_count[GIB_PARTS * 16];
static float s_part_lowest, s_part_highest;
static float s_body_lowest; /* of the skin of the whole body drawn last, in metres */

/* The table of the model as the pack holds it: the stride, the count, then the bones. */
static struct {
    BoxContactPartTable head;
    ModelBoneRecord bones[BONES];
} s_table;

/* The skeleton of the fake model, whose axes have y up and face +z. */
const DollSkeleton *DollSkeleton_Find(const int32_t *parents, uint32_t count) {
    static const int32_t hangs[BONES] = {-1, ROOT, HIP, HIP};
    static const uint32_t anatomies[BONES] = {[HIP] = MOTECH_ANATOMY_SPINE, [CHEST] = MOTECH_ANATOMY_SPINE, [LEG] = MOTECH_ANATOMY_HIP};
    static const DollSkeleton fake = {hangs, anatomies, BONES, {0, 0, 0, 1}};
    return count == BONES && memcmp(parents, hangs, sizeof hangs) == 0 ? &fake : NULL;
}

/* The gib sheet of the fake model, in its own units from the ground: the hip is the torso, the chest the head and the leg a leg. The
 * test says whether a fighter has one and whether it is a machine. */
static bool s_comes_apart = true, s_machine, s_colored;
static bool s_worn; /* the player wears a look with this sheet */
static const GibSheet *s_worn_sheet;
bool Fighter_PlayContact(SharedPlayer *player, const char *cue) {
    (void)player, (void)cue;
    return false; /* no look here brings a gib sound */
}
bool Fighter_ComesApart(const SharedPlayer *player) {
    (void)player;
    return s_comes_apart;
}
bool Fighter_LookSheet(const SharedPlayer *player, const GibSheet **sheet) {
    (void)player;
    if (s_worn)
        *sheet = s_worn_sheet;
    return s_worn;
}
bool GibCast_Skin(const GibWho *who, GibSkin *skin) {
    Test_Check(who->joints == BONES && who->body == 0 && who->costume == 0, "the body and the costume of who is hit");
    *skin = (GibSkin){.oil = s_machine};
    return true;
}
static const float HEIGHTS[BONES] = {0, 45, 60, 42.5f}; /* where its bones stand */
bool GibCast_Sheet(const GibWho *who, GibSheet *sheet, float (*standing)[16]) {
    Test_Check(who->joints == BONES && who->body == 0 && who->costume == 0, "the body and the costume of who died");
    *sheet = (GibSheet){.owners = {[CHEST] = GIB_HEAD, [LEG] = GIB_LEFT_LEG}, .skin = {.texture = "flesh", .colored = s_colored, .oil = s_machine}};
    for (int part = 0; part < GIB_PARTS; part++)
        sheet->regions[part] = (GibRegion){{-99, -99, -99}, {99, 99, 99}, {0, 66, 0}, {0, 1, 0}};
    sheet->regions[GIB_LEFT_LEG].point.y = 36;
    sheet->regions[GIB_LEFT_LEG].normal.y = -1;
    for (int b = 0; b < BONES; b++) {
        const float at[16] = {[0] = 1, [5] = 1, [10] = 1, [13] = HEIGHTS[b], [15] = 1};
        memcpy(standing[b], at, sizeof at);
    }
    return true;
}

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}
struct MoTechEngine *Sys_Engine(void) {
    return NULL;
}
MoTechCvarRegistry *motech_engine_cvars(struct MoTechEngine *engine) {
    (void)engine;
    return NULL;
}
int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    if (strcmp(name, "g_gibs") == 0) {
        *value = s_gibs;
    } else if (strcmp(name, "g_censoredModels") == 0) {
        *value = s_censored;
    } else if (strcmp(name, "g_blood") == 0) {
        *value = s_blood;
    } else {
        Test_Check(strcmp(name, "g_ragdoll") == 0 || strcmp(name, "g_corpsefade") == 0, "five settings are read");
        *value = strcmp(name, "g_ragdoll") == 0 ? s_ragdoll : s_fade;
    }
    return MOTECH_OK;
}
/* The fake record of a matrix is its sixteen floats. */
void GraphU64_PackFixedMatrix(float *source, void *record) {
    memcpy(record, source, 16 * sizeof *source);
}
void Graphu64_UnpackFixedMatrix(float *matrix, void *record) {
    memcpy(matrix, record, 16 * sizeof *matrix);
}
void **Gobjinst_RequestAnimatedModelVariant(void *actor, s32 variant) {
    static void *block = &s_table;
    (void)actor, (void)variant;
    return &block;
}
s32 Gobjinst_BuildAnimatedPose(void *actor, s32 mode) {
    (void)mode;
    ((LevelActor *)actor)->animationMatrices = s_bones[((SharedPlayer *)actor)->playerIndex];
    return 1;
}
void Cache_UnlockResource(void *cache, void *resource) {
    (void)cache, (void)resource;
}
uint32_t Geometry_ModelBlockKey(const void *pack) {
    (void)pack;
    return MODEL_KEY;
}
void *Geometry_ModelHitboxes(uint32_t key) {
    return key == MODEL_KEY ? &s_table : NULL;
}
static bool is_part(uint32_t key) {
    return key >= GEOMETRY_PACK_KEY + 0x200000u &&
           key - (GEOMETRY_PACK_KEY + 0x200000u) < sizeof s_part_held / sizeof s_part_held[0];
}
bool Geometry_ModelHeld(uint32_t key) {
    if (is_part(key))
        return s_part_held[key - (GEOMETRY_PACK_KEY + 0x200000u)];
    return key == MODEL_KEY && s_model_held;
}
/* The skin of each bone: a block around its place, half as large as it shows. */
typedef struct Block {
    float bottom, top, thick;
} Block;
static const Block BLOCKS[BONES] = {[HIP] = {0, 15, 8}, [CHEST] = {0, 30, 9}, [LEG] = {-40, 0, 5}};
static Block s_blocks[BONES];

/* The model of the three bones that show: one block on each. The hip also
 * has a flag that hangs far below it and that no draw of this fighter shows. */
const Pack_Model *Geometry_ModelPack(uint32_t key) {
    enum { PIECES = SHOWN + 1, CORNERS = 8, SIDES = 36 };
    static R_Vertex vertices[PIECES * CORNERS];
    static uint16_t indices[PIECES * SIDES];
    static Pack_ModelPart parts[PIECES];
    static R_MaterialDef material;
    static Pack_Model model = {.vertices = vertices, .indices = indices, .parts = parts, .materials = &material,
                               .vertex_count = PIECES * CORNERS, .index_count = PIECES * SIDES, .part_count = PIECES,
                               .material_count = 1, .bone_count = BONES};
    static const uint16_t faces[SIDES] = {0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5, 0, 1, 5, 0, 5, 4,
                                          2, 6, 7, 2, 7, 3, 0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6};
    static const Block flag = {-94, -86, 4};
    static float bind[BONES][16];
    for (int b = 0; b < BONES; b++)
        bind[b][0] = bind[b][5] = bind[b][10] = bind[b][15] = 1;
    model.bind = key == MODEL_KEY ? NULL : bind; /* of a pack character alone */
    Test_Check(key == MODEL_KEY || key == GEOMETRY_PACK_KEY + LOOK, "the parts are cut from the model it died in");
    for (uint32_t b = 0; b < PIECES; b++) {
        const Block block = b < SHOWN ? s_blocks[HIP + b] : flag;
        for (uint32_t v = 0; v < CORNERS; v++) {
            float *at = vertices[b * CORNERS + v].position;
            at[0] = (v & 1u) ? block.thick : -block.thick;
            at[1] = (v & 2u) ? block.top : block.bottom;
            at[2] = (v & 4u) ? block.thick : -block.thick;
        }
        for (uint32_t i = 0; i < SIDES; i++)
            indices[b * SIDES + i] = (uint16_t)(b * CORNERS + faces[i]);
        parts[b] = (Pack_ModelPart){.first_index = b * SIDES, .index_count = SIDES, .bone = b < SHOWN ? HIP + b : HIP,
                                    .mode = b < SHOWN ? 0 : HIDDEN_MODE};
    }
    return &model;
}
bool Geometry_FallenPartShows(const struct Shared_PlayerSettingsRecord *record, uint32_t mode) {
    Test_Check(record != NULL, "the record of the dead says what shows");
    return mode != HIDDEN_MODE;
}
R_ModelHandle R_ModelRegister(const Pack_Model *model) {
    Test_Check(model->vertex_count > 0, "a part goes to the renderer whole");
    return 1;
}
void Geometry_ModelAdopt(uint32_t key, R_ModelHandle handle, Pack_Model *model) {
    Test_Check(handle != R_MODEL_INVALID && is_part(key) && !Geometry_ModelHeld(key) && model->vertex_count > 0, "a part gets a key of its own");
    const uint32_t slot = key - (GEOMETRY_PACK_KEY + 0x200000u);
    Test_Check(model->vertex_count <= SKIN_MOST, "the skin of a part fits");
    s_skin_count[slot] = model->vertex_count;
    for (uint32_t v = 0; v < model->vertex_count; v++)
        memcpy(&s_skin[slot][v], model->vertices[v].position, sizeof s_skin[slot][v]);
    for (uint32_t i = 0; i < model->material_count; i++)
        free(model->materials[i].images);
    free(model->materials), free(model->vertices), free(model->normals), free(model->indices), free(model->parts);
    *model = (Pack_Model){0};
    s_part_held[slot] = true;
    s_adopted++;
}
void Geometry_ModelDrop(uint32_t key) {
    Test_Check(is_part(key) && Geometry_ModelHeld(key), "a part is dropped once");
    s_part_held[key - (GEOMETRY_PACK_KEY + 0x200000u)] = false;
    s_dropped++;
}
s32 Player_GetMaxHealth(void *player) {
    (void)player;
    return 100 * 256;
}
CQuatern Graphu64_BuildDirectionQuaternion(f32 *direction) {
    (void)direction;
    return (CQuatern){0};
}
s32 Particle_SpawnEffectGroup(struct EffectSystem *sys, void *source, void *owner, s32 *refCount, void *followTarget,
                              s32 kind, CVector3 velocity, CQuatern rotation, CVector3 pos, CVector3 *aim, s32 mode,
                              s32 flags) {
    (void)sys, (void)refCount, (void)followTarget, (void)rotation, (void)aim, (void)mode;
    const LevelActor *from = source;
    Test_Check(from->kind == 0 && owner == NULL, "no player carries the blood of a part");
    Test_Check(from->position0.x == pos.x && from->position0.y == pos.y && from->position0.z == pos.z,
               "it comes from its place");
    Test_Check(isfinite(velocity.x) && isfinite(velocity.y) && isfinite(velocity.z), "at a speed");
    Test_Check(kind == KIND_SPLASH || kind == KIND_JET, "a splash or a jet");
    Test_Check(s_spray_count < BLOOD_MOST, "room for the blood");
    s_sprays[s_spray_count++] = (Spray){kind, flags, motech_vec3(pos.x / 100, pos.y / 100, pos.z / 100)};
    return 0;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)position, (void)owner;
    s_gib_sounds += cue == 2555;
    return 0;
}
void Geometry_ModelBlockWrite(void *pack, uint32_t key) {
    memcpy(pack, &key, sizeof key);
}
s32 Visdata_TestBoxAgainstFrustum(void *planes, void *bounds) {
    const Box *box = bounds;
    (void)planes;
    Test_Check(box->min.x < box->max.x && box->max.x - box->min.x < 600, "the box of a body has its size");
    return 1;
}
void Scene_SampleWorldLighting(Shared_World *world, CVector3 *position, Shared_ParticleLighting *out) {
    (void)world, (void)position, (void)out;
}
void Geometry_InvalidateMaterialKeys(void) {
}
void TextLoad_ResetTextureCache(void) {
}
/* What the last pass published for the renderer to glide: the owners of the draws, as the model draw names them. */
enum { POSES_MOST = FIGHTER_DOLLS_MOST + GIB_PARTS * 16 };
typedef struct Posed {
    uint64_t owner;
    uint32_t bone; /* the one that is looked at: the hip of a body, the one bone of a part */
    bool cut;
    float step[3]; /* of its contact shadow */
    CVector3 shaded;
} Posed;
static Posed s_posed[POSES_MOST];
static size_t s_posed_count;
static uint64_t s_owner;
static float s_step[3];

void Geometry_PoseOwner(const void *owner) {
    s_owner = (uint64_t)(uintptr_t)owner;
}
void Geometry_StepSet(const float step[3]) {
    for (int k = 0; k < 3; k++)
        s_step[k] = step != NULL ? step[k] : 0.0f;
}

/* Publishes the bone records of a draw as the model draw does. */
static void publish(const float *m, uint32_t bones, uint32_t looked_at) {
    Test_Check(s_owner != 0 && s_posed_count < POSES_MOST, "a body and a part are drawn under an owner");
    const bool cut = R_InterpGlobalOwnerCut(s_owner);
    for (uint32_t i = 0; i < bones; i++)
        R_InterpGlobalRecord(s_owner, R_INTERP_ACTOR_BONE, i, bones, 0, &m[(size_t)i * 16], R_INTERP_FLAG_NONE);
    s_posed[s_posed_count++] = (Posed){.owner = s_owner, .bone = looked_at, .cut = cut};
}
/* The one pack character of the test: the fake model again, with a stance and a sheet of its own and no model in its files, since the
 * game took that out as it loaded. */
bool Fighter_DeathOf(SharedPlayer *player, CVector3 before, FighterDeath *out) {
    static MoTechPose stance[BONES], now[BONES];
    static MoTechSkeletonJoint joints[BONES];
    static GibSheet sheet;
    static Pack_Fighter files = {.joints = joints, .joint_count = BONES, .stance = stance};
    static float standing[BONES][16];
    static int rig; /* only its address counts */
    (void)before;
    Test_Check(player->record->look == LOOK, "the pack character of this match");
    const GibWho who = {.joints = BONES};
    (void)GibCast_Sheet(&who, &sheet, standing);
    files.gibs = s_comes_apart ? &sheet : NULL;
    for (int b = 0; b < BONES; b++)
        stance[b] = now[b] = (MoTechPose){{0, HEIGHTS[b], 0}, {0, 0, 0, 1}};
    *out = (FighterDeath){&files, (const FighterRig *)&rig, LOOK, now, now};
    return true;
}
void Fighter_LookRecords(const FighterDeath *look, const MoTechPose *joints, uint32_t (*records)[16]) {
    (void)look, (void)joints;
    memcpy(records, s_bones[0], sizeof s_bones[0]);
}
static float s_wall; /* metres along x to a wall that faces the origin, 0 without one */
bool Fighter_Ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 corners[8] = {{-90, 0, -90}, {-90, 0, 90}, {90, 0, 90}, {90, 0, -90}};
    static const uint32_t indices[12] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
    static const uint16_t surfaces[4] = {0};
    (void)low, (void)high;
    const MoTechVec3 wall[4] = {{s_wall, 0, -90}, {s_wall, 0, 90}, {s_wall, 20, 90}, {s_wall, 20, -90}};
    memcpy(corners + 4, wall, sizeof wall);
    *out = (MoTechLevelMesh){corners, indices, surfaces, s_wall > 0 ? 8 : 4, s_wall > 0 ? 4 : 2};
    return true;
}

/* What the last pass drew: where the hip of each body is, in metres. */
static int s_drawn;
static float s_size = 2; /* the length of the x axis a body is drawn with */
static MoTechVec3 s_hips[FIGHTER_DOLLS_MOST];
static MoTechVec3 s_part_places[GIB_PARTS * 16]; /* the middle of each part, in the order they were drawn */
void Geometry_DrawFallenParts(void **resource, const struct Shared_PlayerSettingsRecord *record, void *matrix, void *lights,
                              int32_t variation) {
    const float *m = matrix;
    (void)record, (void)lights, (void)variation;
    if (is_part(*(const uint32_t *)*resource)) {
        Test_Check(Geometry_ModelHeld(*(const uint32_t *)*resource), "a part is drawn while its model is held");
        Test_Check(fabsf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2] - 1) < 0.01f, "a part keeps its size");
        publish(m, 1, 0);
        s_part_places[s_part_draws++] = motech_vec3(m[12] / 100, m[13] / 100, m[14] / 100);
        const uint32_t slot = *(const uint32_t *)*resource - (GEOMETRY_PACK_KEY + 0x200000u);
        float lowest = INFINITY;
        for (uint32_t v = 0; v < s_skin_count[slot]; v++) {
            const MoTechVec3 p = s_skin[slot][v];
            lowest = fminf(lowest, (m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13]) / 100);
        }
        s_part_lowest = fminf(s_part_lowest, lowest);
        s_part_highest = fmaxf(s_part_highest, lowest);
        return;
    }
    Test_Check(*(const uint32_t *)*resource == MODEL_KEY, "a body is drawn with the model it died in");
    Test_Check(fabsf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2] - s_size * s_size) < 0.01f, "at the size it had");
    publish(m, BONES, HIP);
    const float *hip = &m[(size_t)HIP * 16];
    s_hips[s_drawn++] = motech_vec3(hip[12] / 100, hip[13] / 100, hip[14] / 100);
    const Pack_Model *model = Geometry_ModelPack(MODEL_KEY);
    s_body_lowest = INFINITY;
    for (uint32_t p = 0; p < SHOWN; p++) { /* the last part is a flag that does not show */
        const float *own = &m[(size_t)model->parts[p].bone * 16];
        for (uint32_t i = 0; i < model->parts[p].index_count; i++) {
            const float *v = model->vertices[model->indices[model->parts[p].first_index + i]].position;
            s_body_lowest = fminf(s_body_lowest, (own[1] * v[0] + own[5] * v[1] + own[9] * v[2] + own[13]) / 100);
        }
    }
}

/* The contact shadows the last pass asked for. */
static int s_shaded;
static float s_shade_lowest, s_shade_highest; /* of the bases, in metres */
void ContactShadow_Add(CVector3 base, void *floor, bool resting, f32 radius) {
    (void)floor, (void)resting;
    Test_Check(isfinite(base.x) && isfinite(base.y) && isfinite(base.z) && radius > 0,
               "a body casts where it lies");
    Test_Check(s_posed_count > 0, "a shadow follows its draw");
    memcpy(s_posed[s_posed_count - 1].step, s_step, sizeof s_step);
    s_posed[s_posed_count - 1].shaded = base;
    s_shade_lowest = fminf(s_shade_lowest, base.y / 100);
    s_shade_highest = fmaxf(s_shade_highest, base.y / 100);
    s_shaded++;
}
void *Scene_FindFloorPolygon(struct Shared_World *world, struct CVector3_t *position) {
    (void)world, (void)position;
    return NULL;
}

static int draw(void) {
    static GameplayCamera view;
    s_drawn = 0;
    s_part_draws = 0;
    s_posed_count = 0;
    s_part_lowest = INFINITY, s_part_highest = -INFINITY;
    s_shaded = 0;
    s_shade_lowest = INFINITY, s_shade_highest = -INFINITY;
    Fighter_DrawFallen(&view);
    Test_Check(s_shaded == s_drawn + s_part_draws, "every body and every part drawn has one contact shadow");
    return s_drawn;
}

static void step(int frames) {
    for (int i = 0; i < frames; i++) {
        R_InterpGlobalBeginTick();
        Fighter_FallenStep();
    }
}

/* A bone of the model with its hit box. Its skin fills the box at first, and the model is drawn at twice its size. */
static void make_bone(int i, int parent, float share) {
    const float bottom = BLOCKS[i].bottom * share, top = BLOCKS[i].top * share, thick = BLOCKS[i].thick * share;
    ModelBoneRecord *bone = &s_table.bones[i];
    BoxContactTransform *part = (BoxContactTransform *)bone;
    for (unsigned c = 0; c < 8; c++)
        part->corners[c] = (CVector3){(c & 1u) ? thick : -thick, (c & 2u) ? top : bottom, (c & 4u) ? thick : -thick};
    bone->parent = (s8)parent;
    s_blocks[i] = BLOCKS[i];
}

static void make_model(float share) {
    make_bone(ROOT, -1, share);
    make_bone(HIP, ROOT, share);
    make_bone(CHEST, HIP, share);
    make_bone(LEG, HIP, share);
}

static void stand(int i, float x, float z) {
    static const float heights[BONES] = {0, 90, 120, 85};
    SharedPlayer *player = &s_players[i];
    for (int b = 0; b < BONES; b++) {
        float *m = s_bones[i][b];
        memset(m, 0, 16 * sizeof *m);
        m[0] = m[5] = m[10] = 2;
        m[12] = x, m[13] = heights[b], m[14] = z, m[15] = 1;
    }
    player->playerIndex = i;
    player->record = &s_records[i];
    player->health = 100;
    player->actor.kind = 1;
    player->actor.flags = PLAYER_BITS;
    player->actor.behavior.animation = player;
    player->actor.position0 = (CVector3){x, 0, z};
    player->actor.alternateAnimationMatrices = s_bones[i];
    player->weapon.kind = 1;
    player->weapon.flags = PLAYER_BITS;
    player->weapon.behavior.animation = player;
    player->next = i + 1 < PLAYERS ? &s_players[i + 1] : NULL;
}

/* A new match with player 0 at the origin and the others far off, one frame old. */
static void begin(void) {
    Fighter_LevelLeft();
    R_InterpGlobalReset();
    memset(s_records, 0, PLAYERS * sizeof *s_records);
    for (int i = 0; i < PLAYERS; i++)
        stand(i, (float)i * 2000, 0);
    g_gameSession.menu[0].m_ActiveList.head = &s_players[0];
    s_ragdoll = 1, s_fade = 600, s_model_held = true, s_gibs = 1, s_censored = false;
    g_gameSettings.bloodMode = BLOOD_RED;
    s_adopted = s_dropped = s_spray_count = s_mark_count = s_gib_sounds = 0;
    step(1);
    Test_Check(draw() == 0 && !Fighter_HasFallen(&s_players[0]), "nobody lies while all live");
}

static void kill(int i, const FighterHit *hit) {
    if (hit != NULL)
        Fighter_NoteHit(&s_players[i], hit);
    s_players[i].health = 0;
    step(1);
}

/* Player 1 strikes player 0 with a weapon that fires nothing, from the side of -x. Returns how far the body flew. */
static float swing(int weapon, int state) {
    begin();
    SharedPlayer *striker = &s_players[1];
    striker->actor.position0 = (CVector3){-150, 0, 0};
    striker->selectedWeapon = (s16)weapon;
    striker->weapon.behavior.state = (s8)state;
    const FighterHit hit = {&striker->weapon, {-20, 100, 0}, 50, 200, true};
    kill(0, &hit);
    for (int i = 0; i < 4; i++) { /* the same swing strikes on for a few frames and throws no harder */
        Fighter_PushFallen(&hit);
        step(1);
    }
    step(116);
    Test_Check(draw() == 1 && fabsf(s_hips[0].z) < 0.5f * fabsf(s_hips[0].x) + 0.5f, "it flies away from who struck it");
    return s_hips[0].x;
}

static void check_swings(void) {
    const float normal = swing(0, 4), big = swing(0, 8);
    (void)printf("hammer: %.1f m, big swing: %.1f m\n", (double)normal, (double)big);
    Test_Check(normal > 0.7f && normal < 8, "the hammer throws a bit");
    Test_Check(big > 10 && big > 3 * normal, "its big swing throws far");
}

static Shared_Particle shot_of(u16 type, CVector3 velocity) {
    Shared_Particle shot = {.inst = {.kind = 2, .type = type, .velocity = velocity}, .owner = &s_players[1]};
    return shot;
}

static void check_shots(void) {
    begin();
    const Shared_Particle bullet = shot_of(1009, (CVector3){0, 0, 5000});
    const FighterHit hit = {(const LevelActor *)&bullet, {0, 130, -10}, 20, 0, false};
    kill(0, &hit);
    Test_Check(Fighter_HasFallen(&s_players[0]) && draw() == 1, "who dies leaves a body");
    step(150);
    draw();
    (void)printf("a bullet: the hip lies %.2f m along its flight at %.2f m\n", (double)s_hips[0].z, (double)s_hips[0].y);
    Test_Check(s_hips[0].z > 0.2f && s_hips[0].y > 0 && s_hips[0].y < 0.6f, "a bullet throws it along its flight and it lies");

    /* a body stops the next bullet and takes its push */
    const MoTechVec3 lies = s_hips[0];
    CVector3 place = {0, 0, 0};
    const CVector3 above = {lies.x * 100, lies.y * 100 + 300, lies.z * 100}, under = {above.x, -50, above.z};
    const Shared_Particle down = shot_of(1079, (CVector3){0, -5000, 0});
    Test_Check(Fighter_FallenStops(&down, above, under, &place) && place.y > 0 && place.y < above.y, "it stops a shot");
    const CVector3 aside = {above.x + 900, above.y, above.z}, below = {aside.x, -50, aside.z};
    Test_Check(!Fighter_FallenStops(&down, aside, below, &place), "a shot beside it flies on");

    /* an explosion throws it once more */
    const Shared_Particle rocket = shot_of(1002, (CVector3){0, 0, 0});
    const FighterHit blast = {(const LevelActor *)&rocket, {lies.x * 100 - 80, 0, lies.z * 100}, 60, 500, true};
    Fighter_PushFallen(&blast);
    float highest = 0;
    for (int i = 0; i < 90; i++) {
        step(1);
        draw();
        highest = fmaxf(highest, s_hips[0].y);
    }
    (void)printf("explosion: a body went %.1f m up and %.1f m away\n", (double)highest, (double)(s_hips[0].x - lies.x));
    Test_Check(highest > 0.8f && s_hips[0].x > lies.x + 1, "up and away");
}

static void check_blast_kill(void) {
    begin();
    const Shared_Particle rocket = shot_of(1002, (CVector3){0, 0, 0});
    const FighterHit blast = {(const LevelActor *)&rocket, {100, 30, 0}, 100, 500, true};
    kill(0, &blast);
    float highest = 0;
    for (int i = 0; i < 120; i++) {
        step(1);
        draw();
        highest = fmaxf(highest, s_hips[0].y);
    }
    Test_Check(highest > 1.5f && s_hips[0].x < -2, "an explosion throws up and away from its middle");
}

static void check_life(void) {
    begin();
    kill(0, NULL);
    step(150);
    draw();
    (void)printf("killed by no hit: five seconds later the hip is at %.2f m\n", (double)s_hips[0].y);
    Test_Check(s_drawn == 1 && s_hips[0].y < 0.5f, "nobody stands dead on his feet");

    begin();
    kill(0, NULL);
    step(60);
    draw();
    Test_Check(s_drawn == 1 && fabsf(s_hips[0].x) < 1.5f, "without a hit it falls where it stood");
    stand(0, 500, 0);
    Fighter_FallenLeave(&s_players[0]);
    step(30);
    Test_Check(!Fighter_HasFallen(&s_players[0]) && draw() == 1, "its player comes back and the body stays");
    kill(0, NULL);
    step(1);
    Test_Check(draw() == 2, "and dies again, so two lie there");

    s_fade = 4;
    step(1);
    Test_Check(draw() == 2, "both still have time");
    step(120);
    Test_Check(draw() == 0 && Fighter_HasFallen(&s_players[0]), "their time is over, and the dead player stays unseen");

    begin();
    s_fade = 0;
    kill(0, NULL);
    step(900);
    Test_Check(draw() == 1, "with 0 a body waits for its player");
    Fighter_FallenLeave(&s_players[0]);
    Test_Check(draw() == 0, "and goes when he comes back");

    begin();
    s_fade = -1;
    kill(0, NULL);
    step(1200);
    Test_Check(draw() == 1, "with -1 it stays");
    s_model_held = false;
    step(1);
    Test_Check(draw() == 0, "a reload takes the model and the body with it");
}

static void check_none(void) {
    begin();
    s_ragdoll = 0;
    kill(0, NULL);
    Test_Check(draw() == 0 && !Fighter_HasFallen(&s_players[0]), "with ragdolls off the animation shows the death");
    begin();
    kill(0, NULL);
    Test_Check(draw() == 1, "a body");
    s_ragdoll = 0;
    step(1);
    Test_Check(draw() == 0 && !Fighter_HasFallen(&s_players[0]), "that goes as they are switched off");
    begin();
    s_players[0].roundResetWordB = 1;
    kill(0, NULL);
    Test_Check(draw() == 0, "a gibbed fighter leaves none");
    s_players[0].roundResetWordB = 0;
    begin();
    Test_Roles(ROLES_FRAG_TAG);
    G_MonkeyMark(&s_records[0]);
    kill(0, NULL);
    Test_Check(draw() == 0, "nor does the one who is tagged");
    G_RolesEnd();
    begin();
    s_players[0].actor.alternateAnimationMatrices = NULL;
    s_players[0].actor.animationMatrices = NULL;
    kill(0, NULL);
    Test_Check(draw() == 1, "one outside every view falls too");
}

static void rocket_kill(void) {
    static Shared_Particle rocket;
    rocket = shot_of(1002, (CVector3){0, 0, 0});
    const FighterHit blast = {(const LevelActor *)&rocket, {100, 30, 0}, 100, 500, true};
    kill(0, &blast);
}

static void check_gibs(void) {
    begin();
    s_gibs = 3;
    rocket_kill();
    (void)draw();
    Test_Check(Fighter_HasFallen(&s_players[0]) && s_drawn == 0 && s_part_draws == 3 && s_adopted == 3,
               "blown up at HIGH, it lies in parts and in no whole body");
    Test_Check(sprays_of(KIND_SPLASH) >= 3 && sprays_of(KIND_JET) >= 3 && s_gib_sounds == 1,
               "a splash and a jet from each part and the sound");
    const int jets = sprays_of(KIND_JET), splashes = sprays_of(KIND_SPLASH);
    step(90);
    Test_Check(sprays_of(KIND_JET) > jets && sprays_of(KIND_SPLASH) > splashes, "the parts trail and splat");
    s_ragdoll = 0;
    step(1);
    (void)draw();
    Test_Check(s_part_draws == 3 && Fighter_HasFallen(&s_players[0]), "parts stay without ragdolls");
    stand(0, 500, 0);
    Fighter_FallenLeave(&s_players[0]);
    step(1);
    (void)draw();
    Test_Check(s_part_draws == 3 && !Fighter_HasFallen(&s_players[0]), "its player comes back and the parts stay");
    s_fade = 1;
    step(60);
    (void)draw();
    Test_Check(s_part_draws == 0 && s_dropped == 3, "their time is over and their models go");

    begin();
    s_gibs = 2;
    const Shared_Particle bullet = shot_of(1009, (CVector3){0, 0, 5000});
    const FighterHit weak = {(const LevelActor *)&bullet, {0, 130, -10}, 100.0f / 256.0f + 20, 0, false};
    kill(0, &weak);
    Test_Check(draw() == 1 && s_adopted == 0, "a small overkill leaves the body whole");
    begin();
    s_gibs = 2;
    const FighterHit strong = {(const LevelActor *)&bullet, {0, 130, -10}, 80, 0, false};
    kill(0, &strong);
    (void)draw();
    Test_Check(s_part_draws == 3 && sprays_of(KIND_SPLASH) >= 3, "a great one splits it");
    Fighter_LevelLeft();
    Test_Check(s_dropped == 3, "leaving the level takes the parts away");

    begin();
    s_gibs = 0;
    s_players[0].roundResetWordB = 1;
    rocket_kill();
    Test_Check(draw() == 1 && s_adopted == 0 && !Fighter_KeepsGibBurst(&s_players[0]), "OFF leaves a whole body");
    s_gibs = 1;
    Test_Check(Fighter_KeepsGibBurst(&s_players[0]), "ORIGINAL keeps the burst of the cartridge");
    s_gibs = 3;
    Test_Check(!Fighter_KeepsGibBurst(&s_players[0]), "HIGH makes its own");
    s_comes_apart = false;
    Test_Check(Fighter_KeepsGibBurst(&s_players[0]), "a pack character without a gib sheet keeps it");
    s_comes_apart = true;
    s_players[0].actor.type = FRAG_TAG;
    Test_Check(Fighter_KeepsGibBurst(&s_players[0]), "one that never comes apart keeps it");
    s_players[0].roundResetWordB = 0;
    s_players[0].actor.type = 0;
}

/* A pack character comes apart by the sheet of its pack, and one without a sheet leaves no part. */
static void check_pack_gibs(void) {
    begin();
    s_gibs = 3;
    s_records[0].look = LOOK;
    rocket_kill();
    (void)draw();
    Test_Check(s_adopted == 3 && s_part_draws == 3 && s_drawn == 0, "a pack character lies in the parts of its sheet");
    begin();
    s_gibs = 3;
    s_ragdoll = 0;
    s_records[0].look = LOOK;
    s_comes_apart = false;
    rocket_kill();
    Test_Check(draw() == 0 && s_adopted == 0 && !Fighter_HasFallen(&s_players[0]), "one without a sheet stays whole");
    s_comes_apart = true;
}

static R_InterpSample sample_of(const Posed *posed) {
    R_InterpSample sample;
    Test_Check(R_InterpGlobalLookupOwner(posed->owner, R_INTERP_ACTOR_BONE, posed->bone, &sample), "its pose is published");
    return sample;
}

static bool same_matrix(const float a[16], const float b[16]) {
    for (int k = 0; k < 16; k++) {
        if (a[k] != b[k])
            return false;
    }
    return true;
}

/* A picture half way between two ticks draws a thing half way between its two places. */
static void check_half(const R_InterpSample *sample) {
    float half[16];
    R_InterpEvalMatrix(sample->prev, sample->curr, 0.5f, R_INTERP_ACTOR_BONE, half);
    for (int k = 12; k < 15; k++)
        Test_Check(fabsf(half[k] - 0.5f * (sample->prev[k] + sample->curr[k])) < 0.01f, "half way at half a tick");
}

/* A new body or part is drawn where it is at any alpha, and from the next tick it glides from where it was. */
static void check_one_glide(int gibs, size_t count, const char *what) {
    begin();
    s_gibs = gibs;
    rocket_kill();
    (void)draw();
    Test_Check(s_posed_count == count, what);
    static Posed first[POSES_MOST];
    static R_InterpSample born[POSES_MOST];
    for (size_t i = 0; i < count; i++) {
        first[i] = s_posed[i];
        born[i] = sample_of(&first[i]);
        Test_Check(first[i].cut && born[i].snapped && !born[i].moved && same_matrix(born[i].prev, born[i].curr),
                   "a new one is cut, so memory that was drawn before leaves no smear");
        float half[16]; /* a blend rebuilds the turn, so it comes back to within rounding */
        R_InterpEvalMatrix(born[i].prev, born[i].curr, 0.5f, R_INTERP_ACTOR_BONE, half);
        for (int k = 0; k < 16; k++)
            Test_Check(fabsf(half[k] - born[i].curr[k]) < 0.01f, "a new one stands where it is at half a tick");
        Test_Check(first[i].step[0] == 0 && first[i].step[1] == 0 && first[i].step[2] == 0, "nor does its shadow");
    }
    step(1);
    (void)draw();
    Test_Check(s_posed_count == count, what);
    float moved = 0;
    for (size_t i = 0; i < count; i++) {
        const Posed *now = &s_posed[i];
        const R_InterpSample sample = sample_of(now);
        Test_Check(now->owner == first[i].owner && !now->cut && !sample.snapped, "the next tick goes on from it");
        Test_Check(same_matrix(sample.prev, born[i].curr),"from the pose of the tick before");
        check_half(&sample);
        Test_Check(fabsf(now->step[0] - (now->shaded.x - first[i].shaded.x)) < 0.01f && now->step[1] == 0 &&
                       fabsf(now->step[2] - (now->shaded.z - first[i].shaded.z)) < 0.01f,
                   "its shadow glides over the ground with it");
        moved += fabsf(sample.curr[12] - sample.prev[12]) + fabsf(sample.curr[13] - sample.prev[13]);
    }
    Test_Check(moved > 1.0f, "the blast moves it, so there is a way to glide");
}

static void check_glide(void) {
    check_one_glide(1, 1, "one body glides");
    check_one_glide(3, 3, "each part glides");
    s_gibs = 1;
}

/* Each jet of the last step comes from a part of its own, at the place that part is drawn at. */
static void check_jets_at_parts(void) {
    bool used[GIB_PARTS * 16] = {false};
    (void)draw();
    for (int i = 0; i < s_spray_count; i++) {
        if (s_sprays[i].kind != KIND_JET)
            continue;
        int nearest = 0;
        float least = INFINITY;
        for (int part = 0; part < s_part_draws; part++) {
            const float away = motech_vec3_length(motech_vec3_sub(s_sprays[i].place, s_part_places[part]));
            if (away < least && !used[part])
                nearest = part, least = away;
        }
        Test_Check(least < 0.9f, "a jet comes from a part where it is now"); /* the longest part is 0.8 m */
        used[nearest] = true;
    }
}

/* What the marks of a fight have in common, and how many there are of a size. */
static int marks_of(float scale, R_DecalKind kind) {
    int count = 0;
    for (int i = 0; i < s_mark_count; i++) {
        const Mark *mark = &s_marks[i];
        Test_Check(fabsf(mark->place.y) < 0.01f && mark->normal.y > 0.99f, "a mark lies on the floor");
        Test_Check(mark->kind == kind && mark->alpha > 0.5f && mark->alpha < 1, "of what the wounds bleed");
        count += fabsf(mark->scale - scale) < 0.001f;
    }
    return count;
}

/* Blows up player 0 and follows the parts for four seconds. Returns the jets that came after the first step. */
static int bleed_out(int gibs, BloodMode mode, bool censored) {
    begin();
    s_gibs = gibs;
    s_censored = censored;
    g_gameSettings.bloodMode = (u8)mode;
    rocket_kill();
    const int flags = censored ? 3 : 1;
    int trailed = 0;
    float widest = 0;
    for (int i = 0; i < 120; i++) {
        s_spray_count = 0;
        step(1);
        check_jets_at_parts();
        for (int a = 0; a < s_spray_count; a++) {
            Test_Check(s_sprays[a].flags == flags, "every drop has the colour of the wounds");
            for (int b = 0; b < a; b++) {
                if (s_sprays[a].kind == KIND_JET && s_sprays[b].kind == KIND_JET)
                    widest = fmaxf(widest, motech_vec3_length(motech_vec3_sub(s_sprays[a].place, s_sprays[b].place)));
            }
        }
        trailed += sprays_of(KIND_JET);
    }
    Test_Check(trailed == 0 || widest > 1, "the trails part from each other as the parts do");
    return trailed;
}

/* A part whose middle rests a metre over the floor marks it as a small one does. */
static void check_large_part(void) {
    begin();
    s_gibs = 2;
    for (int b = 0; b < BONES; b++) {
        float *m = s_bones[0][b];
        m[0] = m[5] = m[10] = 10; /* five times the size, and high enough to stand clear of the floor */
        m[13] += 400;
    }
    s_players[0].actor.position0.y = 400;
    rocket_kill();
    step(450);
    (void)draw();
    float highest = 0;
    for (int part = 0; part < s_part_draws; part++) {
        const MoTechVec3 place = s_part_places[part];
        bool marked = false;
        for (int i = 0; i < s_mark_count; i++)
            marked = marked || hypotf(s_marks[i].place.x - place.x, s_marks[i].place.z - place.z) < 0.3f;
        Test_Check(marked, "a part leaves a mark where it lies");
        highest = fmaxf(highest, place.y);
    }
    Test_Check(s_part_draws == 3 && highest > 0.8f, "one of them is large");
}

/* Who bleeds oil: a machine by the skin of its body or of its look, and everyone with CENSORED MODELS. */
static void check_oil(void) {
    static const GibSheet metal = {.skin = {.oil = true}}, flesh;
    SharedPlayer *player = &s_players[0];
    begin();
    Test_Check(!Fighter_BleedsOil(player), "flesh bleeds blood");
    s_censored = true;
    Test_Check(Fighter_BleedsOil(player), "CENSORED MODELS bleed oil");
    s_censored = false;
    s_machine = true;
    Test_Check(Fighter_BleedsOil(player), "a machine does");
    s_worn = true;
    s_worn_sheet = &flesh;
    Test_Check(!Fighter_BleedsOil(player), "the look of flesh over it does not");
    s_worn_sheet = NULL;
    Test_Check(!Fighter_BleedsOil(player), "nor does a look without a sheet");
    s_machine = false;
    s_worn_sheet = &metal;
    Test_Check(Fighter_BleedsOil(player), "the look of a machine does");
    const u16 type = player->actor.type;
    player->actor.type = (u16)g_fragTagModelId;
    Test_Check(!Fighter_BleedsOil(player), "the monkey is flesh, whoever it was");
    player->actor.type = type;
    s_worn = false;
}

static void check_blood(void) {
    for (int gibs = 0; gibs <= 1; gibs++)
        Test_Check(bleed_out(gibs, BLOOD_RED, false) == 0 && s_mark_count == 0, "OFF and ORIGINAL split nobody and mark nothing");

    Test_Check(bleed_out(2, BLOOD_RED, false) > 0, "HIGH trails");
    const int high = s_mark_count;
    Test_Check(high >= 3 && marks_of(0.8f, R_DECAL_BLOOD) == high, "each part leaves marks of one size at HIGH");

    Test_Check(bleed_out(3, BLOOD_RED, false) > 0, "EXTREME trails");
    const int strikes = marks_of(1.4f, R_DECAL_BLOOD), drips = marks_of(0.6f, R_DECAL_BLOOD);
    (void)printf("marks: %d at HIGH, %d and %d drips at EXTREME\n", high, strikes, drips);
    Test_Check(strikes >= 3 && drips >= 3 && strikes + drips == s_mark_count, "larger ones at EXTREME, and drips under each part");
    Test_Check(s_mark_count > high, "and more of them");

    (void)bleed_out(3, BLOOD_GREEN, false);
    Test_Check(s_mark_count > 0 && marks_of(1.4f, R_DECAL_BLOOD) > 0, "GREEN blood leaves marks of blood");
    (void)bleed_out(3, BLOOD_RED, true);
    Test_Check(s_mark_count > 0 && marks_of(1.4f, R_DECAL_OIL) > 0, "CENSORED MODELS leave oil");
    s_machine = true;
    begin();
    s_gibs = 3;
    rocket_kill();
    Test_Check(s_spray_count > 0 && s_sprays[0].flags == 3, "a machine bleeds oil");
    step(120);
    Test_Check(s_mark_count > 0 && marks_of(1.4f, R_DECAL_OIL) > 0, "and marks the level with it");
    s_machine = false;
    s_colored = true;
    (void)bleed_out(3, BLOOD_RED, false);
    Test_Check(s_mark_count > 0 && marks_of(1.4f, R_DECAL_BLOOD) > 0, "a gib skin with a colour of its own still leaves blood");
    s_colored = false;
    (void)bleed_out(3, BLOOD_NONE, false);
    Test_Check(s_mark_count == 0, "no blood leaves no mark");
    check_large_part();
}

/* Every part of a split fighter comes to lie with its drawn skin on the floor, from the ground and from a fall. */
static void check_grounded(void) {
    static const float heights[] = {0, 150, 900};
    for (size_t h = 0; h < sizeof heights / sizeof heights[0]; h++) {
        begin();
        s_gibs = 3;
        for (int b = 0; b < BONES; b++) {
            float *m = s_bones[0][b]; /* turned by an eighth, so nothing stands along an axis of the world */
            m[13] += heights[h];
            m[0] = m[10] = 1.41421356f;
            m[2] = -1.41421356f, m[8] = 1.41421356f;
        }
        s_players[0].actor.position0.y = heights[h];
        rocket_kill();
        step(450);
        (void)draw();
        (void)printf("parts from %.1f m: the lowest skin of each lies from %.1f to %.1f mm over the floor\n",
                     (double)heights[h] / 100, (double)s_part_lowest * 1000, (double)s_part_highest * 1000);
        Test_Check(s_part_draws == 3 && s_part_lowest > -0.025f && s_part_highest < 0.025f, "no part floats and none sinks");
        Test_Check(s_shade_lowest > -0.025f && s_shade_highest < 0.025f, "the shadow of each part starts at its lowest point");
    }
}

/* A whole body lies with its drawn skin on the floor, up to the 2 cm the engine lets it sink, whether the hit boxes of its
 * model hold that skin or are far smaller. */
static void check_skin_lies(void) {
    static const float shares[] = {1.0f, 0.1f};
    for (size_t s = 0; s < sizeof shares / sizeof shares[0]; s++) {
        for (int way = 0; way < 4; way++) {
            make_model(shares[s]);
            begin();
            const float angle = 1.5707963f * (float)way + 0.4f;
            const Shared_Particle bullet = shot_of(1009, (CVector3){5000 * cosf(angle), 0, 5000 * sinf(angle)});
            const FighterHit hit = {(const LevelActor *)&bullet, {0, 130, 0}, 20, 0, false};
            kill(0, &hit);
            step(450);
            (void)draw();
            (void)printf("hit boxes at %.1f of their size, thrown to %.1f rad: the lowest skin lies %.1f mm over the floor\n",
                         (double)shares[s], (double)angle, (double)s_body_lowest * 1000);
            Test_Check(s_drawn == 1 && s_body_lowest > -0.025f && s_body_lowest < 0.05f, "the skin of a body lies on the floor");
        }
    }
    make_model(1);
}

/* The death animation shows before the body falls: a shot moves it and it still stands for the hold. Two seconds later it is
 * down. */
static void check_reads(void) {
    begin();
    const Shared_Particle bullet = shot_of(1009, (CVector3){0, 0, 5000});
    const FighterHit hit = {(const LevelActor *)&bullet, {0, 130, -10}, 20, 0, false};
    kill(0, &hit);
    step(9);
    draw();
    Test_Check(fabsf(s_hips[0].y - 0.9f) < 0.05f, "it stands in its death animation at first");
    step(60);
    draw();
    Test_Check(s_hips[0].y < 0.6f, "and then it lies there");
}

static bool same_bytes(const void *a, const void *b, size_t bytes) {
    return memcmp(a, b, bytes) == 0;
}

/* Nothing here moves the living. A death beside them, a ragdoll through them, a split fighter and a hit that does not kill
 * leave every byte of a living player as it was. */
static void check_living(void) {
    static SharedPlayer players[PLAYERS];
    static Shared_PlayerSettingsRecord records[PLAYERS];
    static float bones[PLAYERS][BONES][16];
    for (int gibs = 1; gibs <= 3; gibs += 2) {
        begin();
        s_gibs = gibs;
        stand(1, 30, 0); /* close enough for the body to fall through him */
        stand(2, 0, 60);
        s_players[2].actor.motionState = 3;
        step(1);
        memcpy(players, s_players, sizeof players);
        memcpy(records, s_records, sizeof records);
        memcpy(bones, s_bones, sizeof bones);
        const Shared_Particle bullet = shot_of(1009, (CVector3){0, 0, 5000});
        const FighterHit graze = {(const LevelActor *)&bullet, {0, 130, 50}, 5, 0, false};
        Fighter_NoteHit(&s_players[2], &graze);
        rocket_kill();
        for (int i = 0; i < 150; i++) {
            step(1);
            (void)draw();
            Test_Check(same_bytes(&s_players[1], &players[1], 2 * sizeof players[1]), "a death moves no living player");
        }
        Test_Check(same_bytes(&s_records[1], &records[1], 2 * sizeof records[1]) &&
                       same_bytes(s_bones, bones, sizeof bones),
                   "nor what he shows");
        Test_Check(!Fighter_HasFallen(&s_players[1]) && !Fighter_HasFallen(&s_players[2]), "they are drawn as ever");
    }
}

/* A body whose boxes are past what the physics holds still falls, and its simulation stays in numbers. */
static void falls_oversized(const char *what) {
    kill(0, NULL);
    Test_Check(Fighter_HasFallen(&s_players[0]) && draw() == 1, what);
    step(150);
    Test_Check(draw() == 1 && isfinite(s_hips[0].x) && isfinite(s_hips[0].y) && isfinite(s_hips[0].z), what);
}

static void check_oversized(void) {
    begin();
    for (int b = 0; b < BONES; b++) { /* grown to the most: the axes of its bones are longer, its joints stay */
        s_bones[0][b][0] *= 4.5f;
        s_bones[0][b][5] *= 6.75f;
    }
    s_size = 9;
    falls_oversized("a grown fighter leaves a body");
    s_size = 2;

    begin();
    s_blocks[LEG] = (Block){600, 640, 5};
    falls_oversized("a model with skin far from its joint leaves a body");
    make_model(1);
}

/* More die than the world holds. The oldest body makes room, and nothing stops. */
static void check_many(void) {
    begin();
    s_fade = -1;
    enum { DEATHS = FIGHTER_DOLLS_MOST + 7 };
    _Static_assert(DEATHS % PLAYERS == 0, "all players die in every round");
    for (int i = 0; i < DEATHS; i += PLAYERS) {
        for (int p = 0; p < PLAYERS; p++) {
            const int column = (i + p) % 12, row = (i + p) / 12;
            stand(p, (float)column * 250 - 1500, (float)row * 250 - 1500);
            Fighter_FallenLeave(&s_players[p]);
        }
        step(1);
        for (int p = 0; p < PLAYERS; p++)
            s_players[p].health = 0;
        step(1);
    }
    Test_Check(draw() == FIGHTER_DOLLS_MOST, "the world is full of bodies");
}

/* A body that has come to lie, with the blood of the test forgotten. */
static MoTechVec3 rest_body(int gibs) {
    begin();
    s_gibs = gibs;
    kill(0, NULL);
    step(200);
    (void)draw();
    Test_Check(s_drawn == 1 && s_spray_count == 0 && s_mark_count == 0, "a body that only slumps neither splits nor bleeds");
    return s_hips[0];
}

/* A rocket that goes off beside a body and costs a fighter there 60 points. */
static void blast_beside(MoTechVec3 lies) {
    static Shared_Particle rocket;
    rocket = shot_of(1002, (CVector3){0, 0, 0});
    const FighterHit blast = {(const LevelActor *)&rocket, {lies.x * 100 - 80, 0, lies.z * 100}, 60, 500, true};
    Fighter_PushFallen(&blast);
}

/* An explosion beside a body draws blood at every gib level and takes it apart at the levels that split. */
static void check_blasted_body(void) {
    for (int gibs = 0; gibs <= 3; gibs++) {
        blast_beside(rest_body(gibs));
        step(1);
        (void)draw();
        Test_Check(sprays_of(KIND_SPLASH) > 0, "a blasted body bleeds");
        if (gibs < 2) {
            Test_Check(s_drawn == 1 && s_adopted == 0 && s_mark_count == 0, "OFF and ORIGINAL keep it whole");
            continue;
        }
        Test_Check(s_drawn == 0 && s_part_draws == 3 && s_adopted == 3 && s_gib_sounds == 1, "HIGH and EXTREME split it");
        Test_Check(Fighter_HasFallen(&s_players[0]) && s_mark_count > 0, "its player stays unseen and the level is marked");
        const int jets = sprays_of(KIND_JET);
        step(30);
        Test_Check(sprays_of(KIND_JET) > jets, "its parts trail");
    }
}

/* A shot into a body that lies bleeds there. Damage adds up from the death, and enough of it takes the body apart. */
static void check_shot_body(void) {
    for (int gibs = 1; gibs <= 2; gibs++) {
        const MoTechVec3 lies = rest_body(gibs);
        const Shared_Particle down = shot_of(1009, (CVector3){0, -5000, 0});
        const CVector3 above = {lies.x * 100, lies.y * 100 + 300, lies.z * 100}, under = {above.x, -50, above.z};
        CVector3 place;
        s_blood = 2;
        s_spatters = 0;
        Test_Check(Fighter_FallenStops(&down, above, under, &place), "it stops a shot");
        Fighter_WoundFallen(&down, place, 30);
        (void)draw();
        Test_Check(sprays_of(KIND_SPLASH) == 1 && s_spatters == 1 && s_drawn == 1 && s_adopted == 0, "one shot draws blood");
        Test_Check(gibs == 1 ? s_mark_count == 0 : s_mark_count == 1, "and marks the floor where marks are left");
        Test_Check(Fighter_FallenStops(&down, above, under, &place), "it stops the next");
        Fighter_WoundFallen(&down, place, 30);
        (void)draw();
        Test_Check(gibs == 1 ? s_drawn == 1 && s_adopted == 0 : s_drawn == 0 && s_part_draws == 3,
                   "past half of full health HIGH splits it");
        s_blood = 1;
    }
}

/* A long fall ends hard: the body bleeds there, and comes apart where the level of gore splits. */
static void check_hard_landing(void) {
    for (int gibs = 1; gibs <= 3; gibs += 2) {
        begin();
        s_gibs = gibs;
        for (int b = 0; b < BONES; b++)
            s_bones[0][b][13] += 900;
        s_players[0].actor.position0.y = 900;
        kill(0, NULL);
        step(150);
        (void)draw();
        Test_Check(sprays_of(KIND_SPLASH) > 0, "a hard landing draws blood");
        Test_Check(gibs == 1 ? s_drawn == 1 && s_adopted == 0 : s_drawn == 0 && s_part_draws == 3, "and splits at EXTREME");
    }
}

/* The big swing throws a fighter into a wall. */
static void check_hard_wall(void) {
    begin();
    s_gibs = 2;
    s_wall = 4;
    SharedPlayer *striker = &s_players[1];
    striker->actor.position0 = (CVector3){-150, 0, 0};
    striker->selectedWeapon = 0;
    striker->weapon.behavior.state = 8;
    const FighterHit hit = {&striker->weapon, {-20, 100, 0}, 5.0f / 256.0f, 200, true};
    kill(0, &hit);
    (void)draw();
    Test_Check(s_drawn == 1, "the swing alone leaves it whole");
    step(45);
    (void)draw();
    Test_Check(sprays_of(KIND_SPLASH) > 0 && s_drawn == 0 && s_part_draws == 3, "the wall takes it apart");
    s_wall = 0;
}

int main(void) {
    MoTechJolt *jolt = NULL;
    Test_Check(motech_jolt_create(&jolt) == MOTECH_OK, "the physics plugin");
    Fighter_FallenBind(motech_jolt_api(jolt));
    s_table.head = (BoxContactPartTable){sizeof(ModelBoneRecord), BONES};
    make_model(1);
    check_swings();
    check_shots();
    check_blast_kill();
    check_life();
    check_none();
    check_gibs();
    check_pack_gibs();
    check_glide();
    check_blood();
    check_oil();
    check_grounded();
    check_skin_lies();
    check_reads();
    check_living();
    check_oversized();
    check_many();
    check_blasted_body();
    check_hard_landing();
    check_hard_wall();
    check_shot_body();
    Fighter_FallenBind(NULL);
    motech_jolt_destroy(jolt);
    return 0;
}
