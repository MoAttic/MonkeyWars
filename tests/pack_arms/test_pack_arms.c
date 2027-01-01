/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pack weapons in play over fakes: a player is armed, fires at a wall and at a foe, reloads, runs dry, throws a
 * shot that bursts, takes a weapon from a pickup and draws it. Bots arm themselves, choose by range and pull the trigger.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "COMMON/ACTOR_STATE_TABLE.H"
#include "COMMON/COLLISION_PROFILES.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/GAME_OPTIONS.H"
#include "PORT/FIGHTER_FALLEN.H"
#include "PORT/PACK_ARMS.H"
#include "PORT/PICKUP_LOOK.H"
#include "PORT/RUNNER_MATCH.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "SYSTEM/EVENTS_APPLYDAMAGEEVENT.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "ARMS/pack_arms.h"
#include "audio/s_events.h"
#include "motech/fs.h"
#include "motech/status.h"
#include "WEAPONS/WEAPON_POOLS.H"
#include "pack_weapon_fixture.h"
#include "qcommon/com_format.h"
#include "qcommon/com_opaque.h"
#include "renderer/r_lights.h"
#include "renderer/r_smoke.h"
#include "tests/test_check.h"
#include "ui/weapon_icon.h"

enum { ZAPPER = PACK_WEAPON_FIRST, BOLT, BROKEN, TWIN, RAZOR, TEK };
enum { WEAPONS = 6, TRACK_BYTES = 16 + 4 * 28, HELD_FIRE = 0x2000, TOGGLE = 0x4000 };

/* ---- the globals of the game ---- */

f32 g_frameElapsedTime = 0.5f; /* a thirtieth of a second */
double g_tickSeconds = 1.0 / 30.0;
Shared_Game g_gameSettings;
GameSession g_gameSession;
Shared_World g_world;
CCollisionInfo2_t g_particleCollisionProbeResult;
CollisionResult *g_collisionCurrentActor;
int g_playerCountedShots[COM_SEAT_MAX];
const ActorStateTable g_packWeaponStates;
Shared_ParticleLighting g_defaultParticleLighting;
static WeaponRecord s_carrier = {.fields = {.model = 1224}, .flags = 3};
WeaponRecord *g_weaponInfoByType[WEAPON_COUNT];

/* ---- the loadout tables of the cartridge, by their counts ---- */

EquipEntry g_loadoutColumnOneItems[4] = {{1, 0, 5, "ONE"}, {1, 0, 3, "ONE"}, {1, 0, 6, "ONE"}, {1, 0, 4, "ONE"}};
EquipEntry g_loadoutWeaponItems[8] = {{1, 0, 1, "TWO"}, {1, 0, 15, "TWO"}, {1, 0, 13, "TWO"}, {1, 0, 9, "TWO"},
                                      {1, 0, 8, "TWO"}, {1, 0, 14, "TWO"}, {1, 0, 7, "TWO"},  {1, 0, 2, "TWO"}};
EquipEntry g_loadoutColumnFourItems[3] = {{1, 0, 10, "THREE"}, {1, 0, 12, "THREE"}, {1, 0, 11, "THREE"}};
EquipmentScreen *g_equipmentAndResultsScreen;

/* ---- one pack with its weapons. Two of them stay hidden but for the tests that show them ---- */

static const Pack_AmmoPool s_pools[] = {
    FX_ARMS_POOL, {.id = "tek", .title = "Tek", .kind = PACK_POOL_POWER_PICKUP, .max = 5, .start = 2, .pickup_amount = 2}};
static Pack_Weapon s_weapons[WEAPONS];
static Pack_Additive s_pack = {.id = "zest", .weapons = s_weapons, .weapon_count = WEAPONS};

size_t Pack_AdditiveCount(void) { return 1; }
const Pack_Additive *Pack_AdditiveAt(size_t index) { return index == 0 ? &s_pack : NULL; }
bool Pack_EntryOpen(const Pack_Additive *pack, Pack_List list, const char *id) { return pack == &s_pack && list == PACK_LIST_WEAPONS && id[0] != '\0'; }
void Pack_EntryHide(const char *pack, Pack_List list, const char *id, const char *why) {
    Test_Check(strcmp(pack, "zest") == 0 && list == PACK_LIST_WEAPONS && why[0] != '\0', "a weapon is hidden with a reason");
    for (size_t i = 0; i < WEAPONS; i++) {
        if (strcmp(s_weapons[i].id, id) == 0) {
            s_weapons[i].hidden = true;
        }
    }
}

static bool named(void *user, const char *path) {
    (void)user;
    return path[0] != '\0';
}

static uint8_t s_track[TRACK_BYTES];

static MoTechFsKind kind_of(void *self, const char *path) {
    (void)self;
    if (strcmp(path, "@arms") == 0) {
        return MOTECH_FS_DIR;
    }
    return strcmp(path, "@arms/data/zest/zapper/view.bin") == 0 ? MOTECH_FS_FILE : MOTECH_FS_MISSING;
}

static int read_file(void *self, const char *path, size_t max, void **data, size_t *size) {
    if (kind_of(self, path) != MOTECH_FS_FILE || max < TRACK_BYTES) {
        return MOTECH_ERR_NOT_FOUND;
    }
    *data = calloc(1, TRACK_BYTES + 1);
    if (!*data) {
        return MOTECH_ERR_NOMEM;
    }
    memcpy(*data, s_track, TRACK_BYTES);
    *size = TRACK_BYTES;
    return MOTECH_OK;
}

static MoTechVfs *s_vfs;
MoTechVfs *Geometry_ModelsVfs(void) { return s_vfs; }

/* ---- the renderer, the sounds and the match, faked ---- */

static struct { uint32_t keys[64]; size_t count; } s_models;
static uint32_t s_drawn_key; /* of the model that was drawn last */
static float s_shown[16];    /* the matrix of its first joint */
static SharedPlayer s_players[2];
static int s_drawn, s_queued, s_lines, s_lights, s_smokes, s_sounds, s_shots, s_supplied;
static char s_cues[512];
static uint32_t s_random;
static int s_high = 1; /* the option for the detail of the weapons */

static int s_told, s_told_mode; /* what the body heard: how often, and the last mode */
void Fighter_Fired(SharedPlayer *player, int mode) {
    (void)player;
    s_told++;
    s_told_mode = mode;
}
int use_hd_weapon_models(int mode) { return (void)mode, s_high; }

bool Geometry_ModelHeld(uint32_t key) {
    for (size_t i = 0; i < s_models.count; i++) {
        if (s_models.keys[i] == key) {
            return true;
        }
    }
    return false;
}
void Geometry_ModelAdopt(uint32_t key, R_ModelHandle handle, struct Pack_Model *model) {
    Test_Check(handle != R_MODEL_INVALID && !Geometry_ModelHeld(key) && s_models.count < 64, "each model is adopted once");
    s_models.keys[s_models.count++] = key;
    Pack_ModelFree(model);
}
void Geometry_ModelDrop(uint32_t key) {
    for (size_t i = 0; i < s_models.count; i++) {
        if (s_models.keys[i] == key) {
            s_models.keys[i] = s_models.keys[--s_models.count];
        }
    }
}
void Geometry_ModelBlockWrite(void *block, uint32_t key) { memcpy((uint8_t *)block + 4, &key, sizeof key); }
R_ModelHandle R_ModelRegister(const Pack_Model *model) { return model->vertex_count == 0 ? R_MODEL_INVALID : (R_ModelHandle)7; }
int Pack_ModelLoadPath(const MoTechVfs *vfs, const char *path, Pack_Model *out) {
    (void)vfs;
    *out = (Pack_Model){0};
    if (strstr(path, "gone") != NULL) {
        return MOTECH_ERR_FORMAT;
    }
    const uint32_t bones = strstr(path, "view") != NULL ? 2 : 0;
    out->vertex_count = 3;
    out->vertices = calloc(3, sizeof *out->vertices);
    out->normals = calloc(3, sizeof *out->normals);
    if (!out->vertices || !out->normals) {
        return MOTECH_ERR_NOMEM;
    }
    out->vertices[1].position[2] = 0.9f;
    out->vertices[2].position[1] = 0.2f;
    out->bone_count = bones;
    out->bind = calloc(bones + 1, sizeof *out->bind);
    if (!out->bind) {
        return MOTECH_ERR_NOMEM;
    }
    for (uint32_t b = 0; b < bones; b++) {
        for (size_t i = 0; i < 4; i++) {
            out->bind[b][i * 5] = 1.0f;
        }
    }
    return MOTECH_OK;
}
void Pack_ModelFree(Pack_Model *model) {
    free(model->vertices);
    free(model->normals);
    free(model->bind);
    *model = (Pack_Model){0};
}
void Geometry_DrawModelResource(void **resource, void *matrix, s32 segment, void *lights, struct LitModel *lit, s32 variation) {
    (void)lit;
    (void)variation;
    Test_Check(*resource != NULL && matrix != NULL && segment == 1 && lights != NULL, "a drawn weapon has its model, its place and its light");
    memcpy(&s_drawn_key, (const uint8_t *)*resource + 4, sizeof s_drawn_key);
    memcpy(s_shown, matrix, sizeof s_shown);
    s_drawn++;
}
static float s_lying[16]; /* the matrix of the pickup that was drawn last */
void Geometry_DrawPickupModel(void **resource, void *matrix, void *lights, s32 variation) {
    Geometry_DrawModelResource(resource, matrix, 1, lights, NULL, variation);
    memcpy(s_lying, matrix, sizeof s_lying);
}
/* The clock is the turn, as for a pickup of the game. It hangs a little over its place, so a lift that is lost shows. */
enum { PLACED = 2013, LIFT = 3 };
int InstHdr_GetActorType(void *prop) { return prop != NULL ? PLACED : 0; }
PickupPose Pickup_PoseOf(s32 item, f32 clock) {
    Test_Check(item == PLACED, "the item that the arena places gives the motion");
    return (PickupPose){.yaw = clock, .lift = LIFT, .scale = 1.0f};
}
void Geometry_PoseOwner(const void *owner) { (void)owner; }
void Geometry_QueueKey(uint32_t key, const void *matrix, int segment, const void *lights, struct LitModel *lit, int32_t variation, bool level,
                       uint64_t caster, uint32_t bake) {
    (void)segment, (void)lit, (void)variation, (void)level, (void)caster, (void)bake;
    Test_Check(Geometry_ModelHeld(key) && matrix != NULL && lights != NULL, "a queued model is loaded");
    s_queued++;
}
void Fx_DrawLine(CVector3 from, CVector3 to, f32 width, const f32 color[3], f32 alpha) {
    (void)from, (void)to, (void)color;
    Test_Check(width > 0.0f && alpha >= 0.0f && alpha <= 1.0f, "a line has a width and a strength");
    s_lines++;
}
void R_LightsAdd(float x, float y, float z, float radius, float r, float g, float b, float intensity, unsigned flags) {
    (void)x, (void)y, (void)z, (void)r, (void)g, (void)b, (void)intensity;
    Test_Check(radius >= 50.0f && flags != 0, "a light in world units with its kind");
    s_lights++;
}
bool R_Smoke_SpawnProfile(const float position[3], const R_SmokeProfile *profile) {
    Test_Check(position != NULL && profile != NULL && profile->scale > 0.0f && profile->alpha > 0.0f &&
                   profile->alpha <= 1.0f && profile->puffs >= 1u && profile->puffs <= R_SMOKE_PUFFS,
               "pack weapon spawns a valid smoke profile");
    s_smokes++;
    return true;
}
void Scene_SampleWorldLighting(Shared_World *world, CVector3 *place, Shared_ParticleLighting *out) {
    (void)world, (void)place;
    *out = (Shared_ParticleLighting){0};
}
/* The fakes pack nothing: a record is the matrix as it is. */
void GraphU64_PackFixedMatrix(float *source, void *record) { memcpy(record, source, 64); }
void Graphu64_UnpackFixedMatrix(float *matrix, void *record) { memcpy(matrix, record, 64); }

static bool s_lands; /* the last cue asked for is of a shot that lands */
uint32_t S_PackCue(const char *pack, S_CueOwner kind, const char *owner, const char *cue) {
    Test_Check(strcmp(pack, "zest") == 0 && kind == S_OWNER_WEAPON && owner[0] != '\0', "a cue of the weapon");
    const size_t used = strlen(s_cues);
    if (!Com_Format(s_cues + used, sizeof s_cues - used, "%s ", cue)) {
        s_cues[used] = '\0'; /* the list is full */
    }
    s_lands = strcmp(cue, "impact") == 0 || strcmp(cue, "explode") == 0;
    return 1;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 place, intptr_t owner) {
    (void)place, (void)owner;
    Test_Check(s_lands, "only what a shot does where it lands is a sound of the world");
    s_sounds++;
    return cue;
}
uint32_t G_SoundShot(uint32_t cue, CVector3 place, intptr_t owner, const void *shooter) {
    (void)place, (void)owner;
    Test_Check(shooter == &s_players[0] || shooter == &s_players[1], "a sound of the hands and of the flight names who fires");
    Test_Check(!s_lands, "and what a shot does where it lands names nobody");
    s_sounds++;
    s_shots++;
    return cue;
}
void G_SoundStop(uint32_t voice) { (void)voice; }
void G_Fatal(const char *format, ...) {
    va_list args;
    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    exit(EXIT_FAILURE);
}
s32 Graphu64_NextRandom(void) {
    s_random = s_random * 1103515245u + 12345u;
    return (s32)(s_random >> 16u & 0x7fffu);
}
int Player_GetAmmoCapacity(SharedPlayer *player, int slot) {
    Test_Check(player->actor.definition != NULL, "the capacity is asked of a player with a character alone");
    return slot == 0 ? 200 : 100;
}
int Player_AddAmmo(void *player, int store, int rounds) {
    ((SharedPlayer *)player)->ammo[store] = (s16)(((SharedPlayer *)player)->ammo[store] + rounds);
    s_supplied++;
    return 1;
}
s32 Weaponai_FindNextUsableWeapon(void *player) { return (void)player, 0; }
int Runner_PinnedWeapon(const void *record) { return (void)record, -1; }
bool G_GameModeMayAttack(const SharedPlayer *player) { return (void)player, true; }
void Gsky_StartFade(GameplayCamera *view, s32 a, s32 b, s32 c, s32 d, s32 e, s32 f, s32 g) { (void)view, (void)a, (void)b, (void)c, (void)d, (void)e, (void)f, (void)g; }
CCameraText *Camera_PostScreenMessage(struct ScreenMessageOwner *owner, GameplayCamera *view, u8 *text) { return (void)owner, (void)view, (void)text, NULL; }

/* ---- a world of one wall and the bodies of the players ---- */

static Shared_PlayerSettingsRecord s_records[2];
static AiController s_brain;
static CollisionResult s_hit;
static float s_wall; /* the z of the wall, 0 for none */
static float s_damage;
static int s_blows;
static s32 s_blow_flags;
static float s_bone = 1.0f;

/* An eye that looks along +z of the world. As every eye of the game it looks along its own -z, with its x to the left. */
void Player_BuildPlayerViewTransform(SharedPlayer *player, f32 *matrix) {
    const CVector3 at = player->actor.position0;
    const f32 view[16] = {-1, 0, 0, 0, 0, 1, 0, 0, 0, 0, -1, 0, at.x, at.y + 75.0f, at.z, 1};
    memcpy(matrix, view, sizeof view);
}
/* A sweep along +z: a body is hit within 40 units of its line, and the wall stands across everything. */
s32 CCollision_SweepPoint(void *actor, CVector3 from, CVector3 to, void *profile) {
    float nearest = to.z;
    (void)profile;
    s_hit = (CollisionResult){.normal = {0, 0, -1}};
    g_collisionCurrentActor = &s_hit;
    bool hit = false;
    if (s_wall > 0.0f && from.z < s_wall && to.z >= s_wall) {
        nearest = s_wall;
        hit = true;
    }
    for (size_t i = 0; i < 2; i++) {
        SharedPlayer *player = &s_players[i];
        const float z = player->actor.position0.z;
        if ((void *)player != actor && player->health > 0 && from.z <= z && z < nearest && fabsf(player->actor.position0.x - from.x) < 40.0f) {
            nearest = z;
            s_hit.actor = &player->actor;
            hit = true;
        }
    }
    s_hit.point = (CVector3){from.x, from.y, nearest};
    return hit;
}
s32 Gobjinst_FindNearestBoneBounds(void *actor, CVector3 place, struct Shield *out) {
    (void)actor, (void)place;
    out->factor = s_bone;
    return 1;
}
f32 Gobjinst_GetActorHeight(void *actor) { return (void)actor, 92.0f; }
f32 Gobjinst_GetActorRadius(void *actor) { return (void)actor, 40.0f; }
s32 Events_CanDamageActor(LevelActor *victim, LevelActor *damager) { return victim != damager; }
void Fighter_PushFallen(const FighterHit *hit) {
    Test_Check(hit->damager->kind != 1 && hit->blast && hit->radius > 0.0f && hit->health >= 0.0f,
               "a splash reaches the bodies as the blast of nobody");
}
void Events_ApplyDamageEvent(LevelActor *victim, LevelActor *damager, s32 kind, CVector3 place, Shared_DamageParameters params, s32 falloff,
                             s32 knockback, s32 flags) {
    (void)kind, (void)place, (void)knockback;
    Test_Check(victim == &s_players[1].actor && damager == &s_players[0].actor && falloff == 0, "the foe is hurt by the one who fired");
    s_damage += (float)params.damage / 256.0f;
    s_blow_flags = flags;
    s_blows++;
}

/* ---- the bench ---- */

/* The weapon with a view in low detail too. */
static const char s_document[] = "{" FX_ARMS_HEAD("zapper") FX_ARMS_USE("cells") FX_ARMS_VIEW("low", "models/zest/view_low.glb") FX_ARMS_FILES
    FX_ARMS_HIGH FX_ARMS_PLACES FX_ARMS_AMMO FX_ARMS_MODES FX_ARMS_BOT "}";

/* A weapon whose second button turns to another ammunition, as the Tek arrows of a bow. */
static const char s_swapper[] = "{" FX_ARMS_HEAD("zapper") FX_ARMS_USE("cells") FX_ARMS_FILES FX_ARMS_HIGH FX_ARMS_PLACES
    "\"ammo\":{\"magazine\":0,\"reload_seconds\":0},"
    "\"second_button\":\"ammo_swap\",\"alt_ammo_icon\":\"images/zest/icon.png\",\"modes\":[" FX_ARMS_MODE("hitscan", "single", "0", "")
    "," FX_ARMS_MODE("hitscan", "single", "0", ",\"ammo_pool\":\"tek\"") "]," FX_ARMS_BOT "}";

static void fill_pack(void) {
    static const char *const ids[WEAPONS] = {"zapper", "bolt", "broken", "twin", "razor", "tek"};
    static const Pack_WeaponSource source = {.has = named, .pools = s_pools, .pool_count = 2};
    const uint32_t words[3] = {1, 2, 6};
    static const uint8_t magic[4] = {'M', 'T', 'C', 'L'};
    memcpy(s_track, magic, sizeof magic);
    memcpy(s_track + 4, words, sizeof words);
    for (size_t k = 0; k < 4; k++) {
        const float still[7] = {0, 0, 0, 0, 0, 0, 1};
        memcpy(s_track + 16 + k * sizeof still, still, sizeof still);
    }
    for (size_t i = 0; i < WEAPONS; i++) {
        char why[256];
        Pack_Weapon *weapon = &s_weapons[i];
        const char *const document = i == 0 ? s_document : i == TEK - PACK_WEAPON_FIRST ? s_swapper : FX_ARMS;
        Test_Check(Pack_WeaponParse(document, strlen(document), "zapper", &source, &weapon->spec, why, sizeof why) == MOTECH_OK, why);
        Com_Text(weapon->id, sizeof weapon->id, "%s", ids[i]);
        Com_Text(weapon->pack, sizeof weapon->pack, "zest");
        Com_Text(weapon->name, sizeof weapon->name, "zest:%s", ids[i]);
        Com_Text(weapon->title, sizeof weapon->title, "%s", ids[i]);
    }
    s_weapons[1].spec.keys = PACK_KEYS_POWER;
    s_weapons[1].spec.ammo = (Pack_WeaponAmmo){.store = PACK_AMMO_ENERGY, .start = 10, .pickup = 2};
    for (size_t m = 0; m < PACK_WEAPON_MODES; m++) {
        s_weapons[1].spec.modes[m].store = PACK_AMMO_ENERGY;
        s_weapons[1].spec.modes[m].pool = NULL;
    }
    s_weapons[TEK - PACK_WEAPON_FIRST].spec.keys = PACK_KEYS_COUNT; /* no loadout, pickup or bot draws it */
    s_weapons[2].spec.keys = PACK_KEYS_EXPLOSIVES;
    s_weapons[3].spec.keys = PACK_KEYS_POWER; /* it shares the pool of the zapper */
    s_weapons[3].hidden = s_weapons[4].hidden = true;
    Pack_WeaponSpec *razor = &s_weapons[4].spec;
    Com_Text(razor->slot_group, sizeof razor->slot_group, "thrown");
    razor->rank = PACK_RANK_THROWN;
    razor->keys = PACK_KEYS_ENERGY;
    razor->ammo = (Pack_WeaponAmmo){.store = PACK_AMMO_NONE};
    razor->mode_count = 1;
    razor->second_button = PACK_SECOND_NONE;
    razor->modes[0] = (Pack_WeaponMode){.kind = PACK_FIRE_PROJECTILE, .damage = 12.0f, .head = 1.0f, .limb = 1.0f, .interval = 0.5f, .range = 80.0f, .pellets = 1,
                                        .projectile = {.model = "models/zest/shot.glb", .scale = 1.0f, .speed = 30.0f, .life = 1.0f, .turn_rate = 720.0f}};
    Com_Text(s_weapons[2].spec.model_world, sizeof s_weapons[2].spec.model_world, "models/zest/gone.glb");
    static const MoTechFs fs = {.kind = kind_of, .read = read_file};
    s_vfs = motech_vfs_create();
    motech_vfs_set_fs(s_vfs, &fs);
    Test_Check(motech_vfs_add_layer(s_vfs, "arms", "@arms") == MOTECH_OK, "the files in memory");
}

/** Two players face each other, the foe 10 m along +z. The first holds what its record says. */
static SharedPlayer *stand(float foe_z) {
    PackArms_Reset();
    memset(s_players, 0, sizeof s_players);
    memset(s_records, 0, sizeof s_records);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&s_brain, 0, sizeof s_brain);
    g_gameSettings.local = 1;
    for (size_t i = 0; i < 2; i++) {
        SharedPlayer *player = &s_players[i];
        player->playerIndex = (s32)i;
        player->record = &s_records[i];
        player->health = 100 * 256;
        player->actor.definition = &s_pack; /* any character: the fakes read none of it */
        player->actor.kind = 1;
        player->actor.flags = 0x100000;
        player->actor.behavior.animation = player;
        player->weapon.behavior.animation = player;
        player->weapon.behavior.state = 2;
        player->weapon.behavior.fireMode = 1;
        s_records[i].rank = (u8)i;
    }
    s_players[1].actor.position0.z = foe_z;
    s_players[0].next = &s_players[1];
    g_gameSession.menu[0].m_ActiveList.head = &s_players[0];
    s_records[0].packWeapons[1] = ZAPPER;
    PackArms_Arm(&s_players[0]);
    s_players[0].selectedWeapon = s_players[0].requestedWeapon = ZAPPER;
    s_damage = s_wall = 0.0f;
    s_bone = 1.0f;
    s_blows = s_drawn = s_queued = s_lines = s_lights = 0;
    s_cues[0] = '\0';
    return &s_players[0];
}

static void ticks(SharedPlayer *player, int count, u32 held) {
    player->inputFlags = (s32)held;
    for (int i = 0; i < count; i++) {
        PackArms_Tick(&player->weapon, &player->weapon.behavior);
        PackArms_Step();
        player->actionFlags = 0;
    }
}

/** The rounds a player has for a weapon, as every page and counter asks for them. */
static s32 rounds_of(const SharedPlayer *player, s32 number) {
    const WeaponRecord *record = Weapon_Info(player, number);
    return record->operations->rounds(player, record, 1);
}

static bool near_to(float a, float b) { return fabsf(a - b) < 0.05f; }

/* ---- the checks ---- */

static void arms_a_seat(void) {
    SharedPlayer *player = stand(500.0f);
    Test_Check(Weapon_InPlace(player, 1) == ZAPPER && Weapon_PlaceOf(player, ZAPPER) == 1, "the weapon stands at its key");
    const WeaponRecord *record = Weapon_Info(player, ZAPPER);
    Test_Check(record->fields.model == 1224 && record->states == &g_packWeaponStates && strcmp(*(const char *const *)record->name, "zapper") == 0,
               "its record hides behind the carrier and has its own name and states");
    Test_Check(record->operations->rounds(player, record, 2) == 24 && record->operations->armed(player, record, 1) &&
                   record->operations->armed(player, record, 2) && !record->operations->armed(player, record, 3),
               "it starts with its rounds");
    Test_Check(record->operations->icon == Pack_ArsenalPictureOf(ZAPPER, PACK_PICTURE_ICON) && record->operations->crosshair == -1, "its pictures");
    Test_Check(!PackArms_Give(player, BROKEN, 4) && s_weapons[2].hidden && Weapon_InPlace(player, 4) < 0, "one that does not load is hidden and held by nobody");
    Test_Check(!PackArms_Give(player, BOLT, 1) && Weapon_InPlace(player, 1) == ZAPPER, "the weapon in hand keeps its key");
    PackArms_Arm(player);
    Test_Check(rounds_of(player, ZAPPER) == 24, "a new round starts afresh");
}

/** What an earlier match left in a record stays out of a one player trial, of a trial of the catalog and of an opponent's hands. */
static void stays_out_of_a_trial(void) {
    static const struct {
        u8 mode, locked;
        bool carried;
    } rows[] = {{0, 0, true}, {1, 0, false}, {2, 0, true}, {4, 0, false}, {5, 0, true}, {1, 1, false}, {2, 1, false}, {5, 1, false}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        SharedPlayer *player = stand(500.0f);
        g_gameSettings.controllerMode = rows[i].mode;
        s_records[0].locked = rows[i].locked;
        PackArms_Arm(player);
        Test_Check((Weapon_InPlace(player, 1) == ZAPPER) == rows[i].carried, "a rack arms the match it was chosen for alone");
    }
}

/** The first reset of a round arms a player who has no character yet. The rounds of the spawn stay as they are then. */
static void arms_before_the_character(void) {
    SharedPlayer *player = stand(500.0f);
    s_records[0].packWeapons[1] = 0;
    s_records[0].packWeapons[5] = BOLT;
    player->actor.definition = NULL;
    player->ammo[1] = 7;
    PackArms_Arm(player);
    PackArms_Supply(player, BOLT);
    Test_Check(Weapon_InPlace(player, 5) == BOLT && player->ammo[1] == 7, "without a character the store keeps the rounds of the spawn");
    player->actor.definition = &s_pack;
    PackArms_Arm(player);
    Test_Check(player->ammo[1] == 10, "with one the weapon brings its own");
    PackArms_Supply(player, BOLT);
    Test_Check(player->ammo[1] == 100, "up to what the character carries");
}

static void fires_at_once(void) {
    SharedPlayer *player = stand(500.0f);
    ticks(player, 1, 0);
    Test_Check(strstr(s_cues, "raise") && strstr(s_cues, "reload"), "a raised weapon loads its magazine");
    ticks(player, 46, 0);
    Test_Check(Weapon_Held(player, ZAPPER)->loaded == 12 && rounds_of(player, ZAPPER) == 24, "a full magazine of the store");
    ticks(player, 1, HELD_FIRE);
    Test_Check(s_blows == 1 && near_to(s_damage, 12.0f) && s_blow_flags == 0x80, "one shot hurts the foe by its damage");
    Test_Check(rounds_of(player, ZAPPER) == 23 && Weapon_Held(player, ZAPPER)->loaded == 11, "and costs a round");
    Test_Check(strstr(s_cues, "fire") && strstr(s_cues, "impact") && s_lights > 0 && s_smokes >= 2,
               "it is heard, shines and emits muzzle and impact smoke");
    Test_Check(s_shots > 0, "and its holder hears the hands as their own");
    PackArms_DrawLines();
    Test_Check(s_lines == 1, "its tracer shows");
    Test_Check(player->pitch < 0.0f && g_playerCountedShots[0] > 0, "it kicks the view up and counts");
    s_bone = 2.5f;
    s_damage = 0.0f;
    ticks(player, 3, HELD_FIRE);
    Test_Check(s_blows == 2 && near_to(s_damage, 24.0f / 2.5f), "on the head its own factor stands in place of the one of the game");
    s_bone = 0.5f;
    s_damage = 0.0f;
    ticks(player, 3, HELD_FIRE);
    Test_Check(near_to(s_damage, 6.0f / 0.5f), "and on a limb");
}

static void runs_dry(void) {
    SharedPlayer *player = stand(500.0f);
    ticks(player, 400, HELD_FIRE);
    Test_Check(s_blows == 24 && rounds_of(player, ZAPPER) == 0, "every round is fired through its reloads");
    Test_Check(player->requestedWeapon == 0, "an empty weapon asks for the next one");
    Test_Check(!Weapon_Info(player, ZAPPER)->operations->armed(player, Weapon_Info(player, ZAPPER), 1), "it is no longer armed");
}

static void throws_and_bursts(void) {
    SharedPlayer *player = stand(500.0f);
    s_wall = 520.0f;
    ticks(player, 47, 0);
    player->actionFlags = TOGGLE;
    ticks(player, 1, 0);
    Test_Check(player->weapon.behavior.fireMode == 2, "the mode button turns to the second mode");
    s_players[1].actor.position0.x = 60.0f; /* beside the line */
    ticks(player, 1, HELD_FIRE);
    ticks(player, 2, 0);
    PackArms_DrawWorld(NULL);
    PackArms_DrawLines();
    Test_Check(s_blows == 0 && s_queued >= 1 && s_lines >= 1 && strstr(s_cues, "flight"), "the shot is in the air and leaves a trail");
    ticks(player, 15, 0);
    Test_Check(s_blows == 0 && strstr(s_cues, "impact") && !strstr(s_cues, "explode"), "it bounces off the wall and flies on");
    ticks(player, 100, 0);
    Test_Check(s_blows == 0 && strstr(s_cues, "explode"), "and bursts at the end of its life, far from the foe");
    s_cues[0] = '\0';
    const uint32_t bounces = s_weapons[0].spec.modes[1].projectile.bounces;
    s_weapons[0].spec.modes[1].projectile.bounces = 0;
    ticks(player, 1, HELD_FIRE);
    ticks(player, 30, 0);
    s_weapons[0].spec.modes[1].projectile.bounces = bounces;
    Test_Check(s_blows >= 1 && s_blow_flags == 0x200 && s_damage > 0.0f && s_damage < 50.0f, "without a bounce it bursts at the wall and the splash reaches the foe");
    Test_Check(strstr(s_cues, "explode") != NULL, "which is heard");
    s_queued = 0;
    ticks(player, 30, 0);
    PackArms_DrawWorld(NULL);
    Test_Check(s_queued == 0, "nothing of it stays");
}

static void lies_in_the_arena(void) {
    SharedPlayer *player = stand(500.0f);
    static struct StaticObject pickup, other;
    other.position.x = 1.0f;
    const s32 first = PackArms_Lying(&pickup), second = PackArms_Lying(&other);
    Test_Check((first == BOLT) != (second == BOLT) && (first == -1 || second == -1), "pickups start at different weapons of the pool");
    struct StaticObject *lies = first == BOLT ? &pickup : &other;
    lies->scale = 0.35f; /* grown to its full size */
    g_world.elapsed = 0.0f;
    Test_Check(PackArms_DrawLying(lies, &g_defaultParticleLighting) && s_drawn == 1, "the pack weapon shows there");
    Test_Check(fabsf(s_lying[0] + 100.0f) < 0.01f && fabsf(s_lying[10] - 100.0f) < 0.01f, "at the size of a figure, along the arena");
    const float height = s_lying[13];
    g_world.elapsed = 1.57079633f; /* a quarter of a turn */
    (void)PackArms_DrawLying(lies, &g_defaultParticleLighting);
    Test_Check(fabsf(s_lying[0]) < 0.01f && fabsf(s_lying[2] - 100.0f) < 0.01f && fabsf(s_lying[8] - 100.0f) < 0.01f,
               "it turns by the clock of the world as every pickup does");
    lies->scale = 0.175f;
    (void)PackArms_DrawLying(lies, &g_defaultParticleLighting);
    Test_Check(fabsf(s_lying[5] - 50.0f) < 0.01f, "and grows as it comes back");
    Test_Check(fabsf((height - LIFT) - 2.0f * (s_lying[13] - LIFT)) < 0.01f && height > LIFT, "over its place, with the lift of its motion");
    lies->scale = 0.35f;
    g_world.elapsed = 0.0f;
    Test_Check(PackArms_MayTake(player, BOLT) && PackArms_Take(player, lies, BOLT), "and is taken");
    Test_Check(Weapon_InPlace(player, 3) == BOLT && player->ammo[1] == 2 && strstr(s_cues, "pickup"), "with its rounds, to key 3");
    Test_Check(!PackArms_MayTake(player, BOLT) && PackArms_Lying(lies) == -1, "none is taken twice, and the next one there is the one of the game");
    player->selectedWeapon = BOLT;
    s_wall = 300.0f;
    ticks(player, 60, HELD_FIRE);
    Test_Check(player->ammo[1] == 0 && Weapon_InPlace(player, 3) < 0, "it goes with its last round");
}

/** Two weapons of one pool share its rounds. The ammunition of the arena fills the pool from its fallback, and the power weapon that
 * fires the last round goes alone. */
static void shares_a_pool(void) {
    SharedPlayer *player = stand(500.0f);
    static struct StaticObject pickup;
    s_weapons[3].hidden = false;
    Test_Check(!Weapon_PoolsWant(player, 1) && !Weapon_PoolsWant(player, 2) && Weapon_PoolsWant(player, 0), "the pool takes the ammunition of its fallback alone");
    Weapon_PoolsRefill(player, 1);
    Test_Check(rounds_of(player, ZAPPER) == 24, "energy is nothing to it");
    Weapon_PoolsRefill(player, 0);
    Test_Check(rounds_of(player, ZAPPER) == 36 && player->ammo[0] == 0, "bullets fill it by its own pickup_amount");
    Test_Check(PackArms_Take(player, &pickup, TWIN) && Weapon_InPlace(player, 3) == TWIN, "a second weapon of the pool is taken");
    Test_Check(rounds_of(player, ZAPPER) == 48 && rounds_of(player, TWIN) == 48, "its rounds come on top, for both");
    Weapon_PoolsRefill(player, 0);
    Weapon_PoolsRefill(player, 0);
    Test_Check(rounds_of(player, TWIN) == 60 && !Weapon_PoolsWant(player, 0), "a full pool takes no more");
    player->pools[Weapon_PoolPlace(player, &s_pools[0])].rounds = 1;
    player->selectedWeapon = TWIN;
    ticks(player, 60, 0);
    ticks(player, 1, HELD_FIRE);
    Test_Check(s_blows == 1 && rounds_of(player, ZAPPER) == 0, "one spends the last round of the other");
    Test_Check(Weapon_InPlace(player, 3) < 0 && Weapon_InPlace(player, 1) == ZAPPER, "the power weapon goes, that of the loadout stays");
    Test_Check(PackArms_Take(player, &pickup, TWIN) && rounds_of(player, ZAPPER) == 12, "the next one brings its rounds again");
    s_weapons[3].hidden = true;
}

/** A boomerang turns back at half of its life and is caught. It needs no rounds and never bursts on an empty way. */
static void comes_back(void) {
    s_weapons[4].hidden = false;
    SharedPlayer *player = stand(5000.0f);
    Test_Check(PackArms_Give(player, RAZOR, 5) && Weapon_InPlace(player, 5) == RAZOR, "it stands on key 5");
    Test_Check(rounds_of(player, RAZOR) == -1 && Weapon_Info(player, RAZOR)->operations->armed(player, Weapon_Info(player, RAZOR), 1), "and is always armed");
    player->selectedWeapon = RAZOR;
    ticks(player, 60, 0);
    s_cues[0] = '\0';
    ticks(player, 1, HELD_FIRE);
    ticks(player, 32, 0);
    s_queued = 0;
    PackArms_DrawWorld(NULL);
    Test_Check(s_queued == 1, "it still flies when its first life is over");
    ticks(player, 28, 0);
    s_queued = 0;
    PackArms_DrawWorld(NULL);
    Test_Check(s_queued == 0 && !strstr(s_cues, "impact") && s_blows == 0, "and is caught, not spent in the air");
    s_weapons[4].hidden = true;
}

/** Equipment Select shows the weapons of the cartridge first and then those of the packs, by the keys and the group of each. */
static void stands_in_the_loadout(void) {
    static const s32 page[EQUIP_ITEM_COLUMNS] = {0, 4, 5, 8, 9, 0};
    Pack_WeaponSpec *twin = &s_weapons[3].spec, *bolt = &s_weapons[1].spec;
    const Pack_WeaponSpec twin_before = *twin, bolt_before = *bolt;
    s_weapons[3].hidden = s_weapons[4].hidden = false;
    Com_Text(twin->slot_group, sizeof twin->slot_group, "bullets");
    twin->rank = PACK_RANK_GAME;
    twin->keys = PACK_KEYS_BULLETS;
    Com_Text(bolt->slot_group, sizeof bolt->slot_group, "arrows");
    bolt->rank = PACK_RANK_POOL;
    bolt->keys = PACK_KEYS_ENERGY;
    Test_Check(Equip_ItemCount(1) == 6 && Equip_ItemCount(2) == 6 && Equip_ItemCount(3) == 10 && Equip_ItemCount(4) == 10 && Equip_ItemCount(5) == 3,
               "each column offers its table and the pack weapons of its keys");
    EquipItem item;
    static const struct { s32 column, value, weapon; } rows[] = {{1, 3, 4}, {1, 4, TWIN}, {1, 5, ZAPPER}, {3, 8, BOLT}, {3, 9, RAZOR}};
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        Test_Check(Equip_ItemAt(rows[i].column, rows[i].value, &item) && item.weapon == rows[i].weapon, "the group of the game, then a pool, then what is thrown");
    }
    Test_Check(!Equip_ItemAt(1, 6, &item) && Equip_PackWeapons() == 4, "and no more");
    Shared_PlayerSettingsRecord record = {0};
    Equip_ArmRecord(&record, page);
    Test_Check(record.packWeapons[1] == TWIN && record.packWeapons[2] == ZAPPER && record.packWeapons[5] == BOLT && record.packWeapons[6] == RAZOR && record.weapons[10] == 1,
               "a rack of them arms the keys 1, 2, 5, 6 and 4");
    *twin = twin_before;
    *bolt = bolt_before;
    s_weapons[3].hidden = s_weapons[4].hidden = true;
}

/** The melee column has the Warhammer and the swung weapons of the packs. The chosen one takes the place of the Warhammer at every spawn,
 * and gives it back once the Warhammer is chosen again. */
static void swings_in_the_loadout(void) {
    static const s32 swung[EQUIP_ITEM_COLUMNS] = {1, 0, 1, 0, 1, 0}, plain[EQUIP_ITEM_COLUMNS] = {0, 0, 1, 0, 1, 0};
    static const s32 emptied[EQUIP_ITEM_COLUMNS] = {-1, 0, 1, 0, 1, 0};
    Pack_WeaponSpec *razor = &s_weapons[4].spec;
    const Pack_WeaponSpec before = *razor;
    EquipItem item;
    Test_Check(Equip_ItemCount(EQUIP_MELEE_COLUMN) == 1 && Equip_ItemAt(EQUIP_MELEE_COLUMN, 0, &item) && item.weapon == 0 &&
                   item.badge == WEAPON_ICON_WARHAMMER && strcmp(item.label, "WARHAMMER") == 0,
               "without a pack the column has the Warhammer alone");
    s_weapons[4].hidden = false;
    Com_Text(razor->slot_group, sizeof razor->slot_group, "melee");
    razor->rank = PACK_RANK_MELEE;
    razor->keys = PACK_KEYS_MELEE;
    Test_Check(Equip_ItemCount(EQUIP_MELEE_COLUMN) == 2 && Equip_ItemCount(3) == 8 && Equip_ItemAt(EQUIP_MELEE_COLUMN, 1, &item) &&
                   item.weapon == RAZOR && item.badge == Pack_ArsenalPictureOf(RAZOR, PACK_PICTURE_ICON),
               "a melee weapon of a pack stands in the melee column alone");

    SharedPlayer *player = stand(500.0f);
    Shared_PlayerSettingsRecord *record = &s_records[0];
    for (size_t gun = 1; gun < WEAPON_COUNT; gun++) {
        player->slots[gun].category = -1; /* the guns of the cartridge are not dealt here */
    }
    for (int life = 0; life < 4; life++) {
        const bool pack = life != 2; /* the Warhammer again, and then the pack weapon once more */
        Equip_ArmRecord(record, pack ? swung : plain);
        Test_Check(record->weapons[0] == !pack && record->packWeapons[0] == (pack ? RAZOR : 0), "the record holds one melee weapon");
        player->slots[0].kind = (s8)record->weapons[0]; /* as the reset of a spawn leaves it */
        player->slots[0].category = 0;
        player->selectedWeapon = player->requestedWeapon = 5;
        PackArms_Arm(player);
        Test_Check(Weapon_InPlace(player, 0) == (pack ? RAZOR : 0) && Weapon_Melee(player) == (pack ? RAZOR : 0), "the spawn puts it in the melee place");
        Test_Check((Weapon_PlaceOf(player, 0) == 0) == !pack && (player->slots[0].kind != 0) == !pack, "and nobody holds two");
    }
    Equip_ArmRecord(record, emptied);
    Test_Check(record->weapons[0] == 1 && record->packWeapons[0] == 0, "an empty column leaves the Warhammer");

    /* A bot draws it now and then, and then has no Warhammer. */
    s_records[0].locked = 1;
    int swings = 0;
    for (int i = 0; i < 200; i++) {
        player->slots[0].kind = 1;
        player->slots[0].category = 0;
        PackArms_Arm(player);
        const bool holds = Weapon_PlaceOf(player, RAZOR) == 0;
        Test_Check(Weapon_Melee(player) == (holds ? RAZOR : 0), "a bot has one melee weapon too");
        swings += holds;
    }
    Test_Check(swings > 60 && swings < 140, "the Warhammer is as likely as the one of the pack");
    *razor = before;
    s_weapons[4].hidden = true;
}

static void draws(void) {
    SharedPlayer *player = stand(500.0f);
    float hand[16] = {2, 0, 0, 0, 0, 2, 0, 0, 0, 0, 2, 0, 0, 90, 0, 1};
    const WeaponOperations *operations = Weapon_Info(player, ZAPPER)->operations;
    operations->drawView(player, &g_defaultParticleLighting);
    operations->drawHeld(player, hand, &g_defaultParticleLighting);
    Test_Check(s_drawn == 2, "the weapon shows before the eye and in the hand");
    Arm *arm;
    const ArmsSeat *seat = Arms_SeatOf(player, &arm);
    float held[16];
    memcpy(held, seat->held, sizeof held);
    Test_Check(near_to(fabsf(held[10]), 100.0f) && near_to(held[0], -held[5]), "a character metre is 100 units in the hand");
    const CVector3 muzzle = Arms_Muzzle(player, arm);
    Test_Check(isfinite(muzzle.x + muzzle.y + muzzle.z), "the muzzle has a place");
    float size = 0.0f;
    Test_Check(PackArms_MenuModel(ZAPPER, &size) != 0 && near_to(size, 0.9f), "the turning model has its longest side");
    Test_Check(PackArms_MenuModel(BROKEN, &size) == 0 && PackArms_MenuModel(5, &size) == 0, "a hidden weapon and one of the cartridge have none");
}

/** A model that its pack places to the right, below and ahead of the eye stands there, for a seat with a camera and without. */
static void stands_before_the_eye(void) {
    static GameplayCamera s_camera;
    Pack_WeaponPose *place = &s_weapons[0].spec.views[PACK_DETAIL_HIGH].place;
    const Pack_WeaponPose before = *place;
    *place = (Pack_WeaponPose){.position = {-0.2f, -0.3f, 0.4f}, .rotation = {0, 0, 0, 1}, .scale = 1.0f};
    for (int seen = 0; seen < 2; seen++) {
        SharedPlayer *player = stand(500.0f);
        memset(&s_camera, 0, sizeof s_camera);
        if (seen) { /* the camera looks along +x of the world, away from the body, so its right is -z */
            const f32 view[16] = {0, 0, 1, 0, 0, 1, 0, 0, -1, 0, 0, 0, 0, 75, 0, 1};
            memcpy(s_camera.viewOrient, view, sizeof view);
            player->view = Com_Opaque(&s_camera);
        }
        Weapon_Info(player, ZAPPER)->operations->drawView(player, &g_defaultParticleLighting);
        const float ahead = seen ? s_shown[12] : s_shown[14], right = seen ? -s_shown[14] : s_shown[12];
        Test_Check(near_to(ahead, 40.0f) && near_to(right, 20.0f) && near_to(s_shown[13], 45.0f), "the model stands ahead, to the right and below");
        Test_Check(near_to(s_shown[seen ? 8 : 10], 100.0f), "and its barrel points ahead");
        Arm *arm;
        (void)Arms_SeatOf(player, &arm);
        if (seen) {
            const CVector3 muzzle = Arms_Muzzle(player, arm);
            Test_Check(muzzle.x > 0.0f, "its muzzle is ahead");
        } else {
            Arms_Fire(player, arm, 0, 1.0f);
            Test_Check(s_blows > 0, "a shot leaves the way the eye looks");
        }
    }
    *place = before;
}

/** Each shot tells the body its mode once, and the record holds what the weapon declares for that mode. */
static void tells_the_body(void) {
    Pack_WeaponMode *mode = &s_weapons[0].spec.modes[0];
    SharedPlayer *player = stand(500.0f);
    const WeaponRecord *record = Weapon_Info(player, ZAPPER);
    Test_Check(record->attacks[0].move == (s32)mode->attack && record->attacks[0].seconds == mode->interval, "the record holds the attack of the mode");
    const int before = g_playerCountedShots[player->playerIndex];
    ticks(player, 47, 0); /* it is raised and loads */
    s_told = 0;
    ticks(player, 30, HELD_FIRE);
    Test_Check(s_told > 0 && s_told == g_playerCountedShots[player->playerIndex] - before && s_told_mode == 1, "the body hears of every shot");
}

/** The option for the detail of the weapons picks the view. A weapon without a low one shows its high one. */
static void draws_in_low_detail(void) {
    SharedPlayer *player = stand(500.0f);
    const WeaponOperations *operations = Weapon_Info(player, ZAPPER)->operations;
    Arm *arm = Arms_Of(ZAPPER);
    operations->drawView(player, &g_defaultParticleLighting);
    Test_Check(s_drawn == 1 && s_drawn_key == Arms_Model(arm, ARMS_PART_VIEW), "the high detail");
    s_high = 0;
    operations->drawView(player, &g_defaultParticleLighting);
    Test_Check(s_drawn == 2 && s_drawn_key == Arms_Model(arm, ARMS_PART_VIEW_LOW) && s_drawn_key != Arms_Model(arm, ARMS_PART_VIEW),
               "the low detail in the middle of a clip");
    const CVector3 muzzle = Arms_Muzzle(player, arm);
    Test_Check(isfinite(muzzle.x + muzzle.y + muzzle.z), "its muzzle has a place");
    const Arm *bolt = Arms_Of(BOLT);
    Test_Check(bolt != NULL && Arms_Detail(bolt) == PACK_DETAIL_HIGH && Arms_Detail(arm) == PACK_DETAIL_LOW, "a weapon without a low view keeps the high one");
    s_high = 1;
}

/** The weapon check of the runner counts each mode by its shots and rations the rounds. */
static void passes_a_check(void) {
    SharedPlayer *player = stand(500.0f);
    RunnerArms seat = {0};
    const unsigned both = (unsigned)RUNNER_PRIMARY_AMMO | (unsigned)RUNNER_ALTERNATE | (unsigned)RUNNER_ALTERNATE_AMMO;
    PackArms_Check(player, ZAPPER, RUNNER_ARMS_SUPPLIED, 1, &seat);
    Test_Check(seat.needs == (both | (unsigned)RUNNER_ALTERNATE_OPEN), "both modes spend rounds and none is locked");
    Test_Check(rounds_of(player, ZAPPER) == 60, "a supplied seat has a full store");
    for (int i = 0; i < 90; i++) {
        ticks(player, 1, 0x2000);
        PackArms_Check(player, ZAPPER, RUNNER_ARMS_SUPPLIED, 0, &seat);
    }
    Test_Check(seat.primary > 0 && seat.spent == seat.primary, "each shot is counted with its round");
    seat = (RunnerArms){0};
    PackArms_Check(player, ZAPPER, RUNNER_ARMS_EMPTY, 1, &seat);
    ticks(player, 30, 0x2000);
    PackArms_Check(player, ZAPPER, RUNNER_ARMS_EMPTY, 0, &seat);
    Test_Check(seat.primary == 0 && seat.spent == 0, "an empty weapon stays silent");
    PackArms_Check(player, ZAPPER, RUNNER_ARMS_SHORT, 1, &seat);
    Test_Check(rounds_of(player, ZAPPER) == 0, "one round short of one is none");
}

static void bots_use_them(void) {
    SharedPlayer *player = stand(500.0f);
    player->computerControlled = 1;
    player->aiController = &s_brain;
    s_brain.player = player;
    s_brain.target = &s_players[1].actor;
    int chosen = 0;
    for (int i = 0; i < 1000; i++) {
        chosen += PackArms_BotChoice(&s_brain, 1) == ZAPPER;
    }
    Test_Check(chosen > 680 && chosen < 820, "a weight of 3 against one other weapon");
    Test_Check(PackArms_BotFires(&s_brain) && s_brain.fireRequested == 1, "it fires at a foe in range");
    ticks(player, 60, 0);
    Test_Check(s_blows > 0 && player->pitch == 0.0f, "and hits without a kick of its view");
    Test_Check(PackArms_BotHolds(&s_brain, ZAPPER) && !PackArms_BotHolds(&s_brain, BOLT) && !PackArms_BotHolds(&s_brain, 5),
               "it goes on with a loaded pack weapon that it owns");
    s_brain.target = NULL;
    Test_Check(PackArms_BotHolds(&s_brain, ZAPPER), "also while it has no target");
    s_brain.target = &s_players[1].actor;
    s_players[1].actor.position0.z = 61.0f * 50.0f;
    Test_Check(!PackArms_BotHolds(&s_brain, ZAPPER), "and not with one that does not reach the foe");
    Test_Check(PackArms_BotChoice(&s_brain, 1) == -1 && PackArms_BotFires(&s_brain) && s_brain.fireRequested == 0, "out of range it does neither");
    player->selectedWeapon = 5;
    Test_Check(!PackArms_BotFires(&s_brain), "a weapon of the cartridge is left to its own table");

    s_records[0].locked = 1;
    s_records[0].packWeapons[1] = 0;
    int armed = 0;
    for (int i = 0; i < 200; i++) {
        PackArms_Arm(player);
        armed += Weapon_PlaceOf(player, ZAPPER) >= 0;
        Test_Check(Weapon_PlaceOf(player, BOLT) < 0, "a power weapon is in no loadout");
    }
    Test_Check(armed > 40 && armed < 100, "a bot draws the weapon for key 1 or 2 now and then");
}

/** The second button held shoots a bow as the second mode: it looses as it is let go, and a stun drops the draw. */
static void draws_a_bow(void) {
    Pack_WeaponSpec *spec = &s_weapons[0].spec;
    const Pack_WeaponSpec before = *spec;
    spec->second_button = PACK_SECOND_FIRE;
    spec->modes[1].trigger = PACK_TRIGGER_DRAW;
    spec->modes[1].windup = 1.0f;
    SharedPlayer *player = stand(500.0f);
    s_wall = 520.0f;
    ticks(player, 47, 0);
    s_cues[0] = '\0';
    ticks(player, 20, TOGGLE);
    Test_Check(player->weapon.behavior.fireMode == 2 && !strstr(s_cues, "flight") && rounds_of(player, ZAPPER) == 24,
               "the draw holds its arrow");
    ticks(player, 1, 0);
    Test_Check(strstr(s_cues, "flight") && rounds_of(player, ZAPPER) == 23, "and looses it as the button is let go");
    ticks(player, 60, 0);
    Test_Check(player->weapon.behavior.fireMode == 1, "the fire button has its mode back");
    s_cues[0] = '\0';
    ticks(player, 20, TOGGLE);
    player->jumpCooldown = 1.0f;
    ticks(player, 5, TOGGLE);
    player->jumpCooldown = 0.0f;
    ticks(player, 1, 0);
    Test_Check(!strstr(s_cues, "flight") && rounds_of(player, ZAPPER) == 23, "a stunned player drops the draw");
    *spec = before;
}

/** A press turns the weapon to its other ammunition, with a count and a picture of its own. */
static void swaps_ammunition(void) {
    SharedPlayer *player = stand(500.0f);
    Test_Check(PackArms_Give(player, TEK, 2), "the weapon is held");
    player->selectedWeapon = player->requestedWeapon = TEK;
    const WeaponRecord *record = Weapon_Info(player, TEK);
    const WeaponOperations *use = record->operations;
    ticks(player, 20, 0);
    Test_Check(use->rounds(player, record, 1) == 24 && use->rounds(player, record, 2) == 2, "it brings both");
    Test_Check(use->store(record, 1) == -1 && use->store(record, 2) == -1 &&
                   use->ammoIcons[1] == Pack_ArsenalPictureOf(TEK, PACK_PICTURE_ALT_AMMO),
               "the counter has both");
    player->weaponChanged = 0;
    player->actionFlags = TOGGLE;
    ticks(player, 1, 0);
    Test_Check(player->weapon.behavior.fireMode == 2 && player->weaponChanged == 1, "a press turns and shows the counter");
    ticks(player, 1, HELD_FIRE);
    Test_Check(use->rounds(player, record, 2) == 1 && use->rounds(player, record, 1) == 24, "a shot spends the other ammunition");
    ticks(player, 10, 0);
    ticks(player, 1, HELD_FIRE);
    ticks(player, 10, 0);
    Test_Check(player->weapon.behavior.fireMode == 1 && use->rounds(player, record, 2) == 0, "and the last one turns back");
    player->actionFlags = TOGGLE;
    ticks(player, 1, 0);
    Test_Check(player->weapon.behavior.fireMode == 1, "there is nothing to turn to");
}

int main(void) {
    for (size_t i = 0; i < WEAPON_COUNT; i++) {
        g_weaponInfoByType[i] = &s_carrier;
    }
    fill_pack();
    arms_a_seat();
    stays_out_of_a_trial();
    arms_before_the_character();
    fires_at_once();
    runs_dry();
    throws_and_bursts();
    lies_in_the_arena();
    shares_a_pool();
    comes_back();
    stands_in_the_loadout();
    swings_in_the_loadout();
    draws();
    stands_before_the_eye();
    tells_the_body();
    draws_in_low_detail();
    passes_a_check();
    bots_use_them();
    draws_a_bow();
    swaps_ammunition();
    PackArms_Shutdown();
    Test_Check(s_models.count == 0, "every model is released");
    for (size_t i = 0; i < WEAPONS; i++) {
        Pack_WeaponFree(&s_weapons[i].spec);
    }
    motech_vfs_destroy(s_vfs);
    puts("pack_arms: ok");
    return 0;
}
