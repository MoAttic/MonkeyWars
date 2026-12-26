/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bodies of the dead: the real glue, the real push table and the real physics over a fake cartridge model of three
 * bones, a hip with a chest over it and one leg under it. World units are hundredths of a metre. */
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
#include "motech/status.h"
#include "motech_jolt.h"
#include "test_check.h"

enum { BONES = 3, PLAYERS = 3, MODEL_KEY = 77, PLAYER_BITS = 0x300000, FRAG_TAG = 999, GIB = 998 };

Shared_World g_world;
GameSession g_gameSession;
Shared_Game g_gameSettings;
int g_fragTagModelId = FRAG_TAG;
s32 g_playerSpecialModelIds[3] = {-1, GIB, -1};

static SharedPlayer s_players[PLAYERS];
static Shared_PlayerSettingsRecord s_records[PLAYERS];
static float s_bones[PLAYERS][BONES][16];
static int s_ragdoll = 1, s_fade = 600;
static bool s_model_held = true;

/* The table of the model as the pack holds it: the stride, the count, then the bones. */
static struct {
    BoxContactPartTable head;
    ModelBoneRecord bones[BONES];
} s_table;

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
    Test_Check(strcmp(name, "g_ragdoll") == 0 || strcmp(name, "g_corpsefade") == 0, "two settings are read");
    *value = strcmp(name, "g_ragdoll") == 0 ? s_ragdoll : s_fade;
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
bool Geometry_ModelHeld(uint32_t key) {
    return key == MODEL_KEY && s_model_held;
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
void Geometry_PoseOwner(const void *owner) {
    (void)owner;
}
bool Fighter_DeathOf(SharedPlayer *player, CVector3 before, FighterDeath *out) {
    (void)player, (void)before, (void)out;
    G_Fatal("no pack character is in this match");
}
void Fighter_LookRecords(const FighterDeath *look, const MoTechPose *joints, uint32_t (*records)[16]) {
    (void)look, (void)joints, (void)records;
    G_Fatal("no pack character is in this match");
}
int FighterRig_Death(const FighterRig *rig, float seconds, MoTechQuat *turns, size_t joint_count);
bool Fighter_Ground(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static const MoTechVec3 corners[4] = {{-90, 0, -90}, {-90, 0, 90}, {90, 0, 90}, {90, 0, -90}};
    static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    static const uint16_t surfaces[2] = {0};
    (void)low, (void)high;
    *out = (MoTechLevelMesh){corners, indices, surfaces, 4, 2};
    return true;
}

/* What the last pass drew: where the hip of each body is, in metres. */
static int s_drawn;
static MoTechVec3 s_hips[FIGHTER_DOLLS_MOST];
void Geometry_DrawFallenParts(void **resource, const struct Shared_PlayerSettingsRecord *record, void *matrix, void *lights,
                              int32_t variation) {
    const float *m = matrix;
    (void)record, (void)lights, (void)variation;
    Test_Check(*(const uint32_t *)*resource == MODEL_KEY, "a body is drawn with the model it died in");
    Test_Check(fabsf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2] - 4) < 0.01f, "at the size it had");
    s_hips[s_drawn++] = motech_vec3(m[12] / 100, m[13] / 100, m[14] / 100);
}

static int draw(void) {
    static GameplayCamera view;
    s_drawn = 0;
    Fighter_DrawFallen(&view);
    return s_drawn;
}

static void step(int frames) {
    for (int i = 0; i < frames; i++)
        Fighter_FallenStep();
}

/* A bone of the model: a box around its place, half as large as it shows, as the model is drawn at twice its size. */
static void make_bone(int i, int parent, float bottom, float top, float thick) {
    ModelBoneRecord *bone = &s_table.bones[i];
    BoxContactTransform *part = (BoxContactTransform *)bone;
    for (unsigned c = 0; c < 8; c++)
        part->corners[c] = (CVector3){(c & 1u) ? thick : -thick, (c & 2u) ? top : bottom, (c & 4u) ? thick : -thick};
    bone->parent = (s8)parent;
}

static void stand(int i, float x, float z) {
    static const float heights[BONES] = {90, 120, 85};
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
    memset(s_records, 0, sizeof s_records);
    for (int i = 0; i < PLAYERS; i++)
        stand(i, (float)i * 2000, 0);
    g_gameSession.menu[0].m_ActiveList.head = &s_players[0];
    s_ragdoll = 1, s_fade = 600, s_model_held = true;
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
    s_records[0].fragTagEnabled = 1;
    g_gameSettings.counters.m_bFragTagOn = 1;
    kill(0, NULL);
    Test_Check(draw() == 0, "nor does the one who is tagged");
    g_gameSettings.counters.m_bFragTagOn = 0;
    begin();
    s_players[0].actor.alternateAnimationMatrices = NULL;
    s_players[0].actor.animationMatrices = NULL;
    kill(0, NULL);
    Test_Check(draw() == 1, "one outside every view falls too");
}

/* More die than the world holds. The oldest body makes room, and nothing stops. */
static void check_many(void) {
    begin();
    s_fade = -1;
    for (int i = 0; i < FIGHTER_DOLLS_MOST + 5; i++) {
        const int column = i % 12, row = i / 12;
        stand(0, (float)column * 250 - 1500, (float)row * 250 - 1500);
        Fighter_FallenLeave(&s_players[0]);
        step(1);
        kill(0, NULL);
    }
    Test_Check(draw() == FIGHTER_DOLLS_MOST, "the world is full of bodies");
}

int main(void) {
    MoTechJolt *jolt = NULL;
    Test_Check(motech_jolt_create(&jolt) == MOTECH_OK, "the physics plugin");
    Fighter_FallenBind(motech_jolt_api(jolt));
    s_table.head = (BoxContactPartTable){sizeof(ModelBoneRecord), BONES};
    make_bone(0, -1, 0, 15, 8);
    make_bone(1, 0, 0, 30, 9);
    make_bone(2, 0, -40, 0, 5);
    check_swings();
    check_shots();
    check_blast_kill();
    check_life();
    check_none();
    check_many();
    Fighter_FallenBind(NULL);
    motech_jolt_destroy(jolt);
    return 0;
}
