/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The player pool, round, combat, hazard, ammunition, respawn and Frag Tag units of the game
 * library. Each scenario runs over memory filled with different poison bytes, and every run must
 * leave the same bits behind. */
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "MENU/ITEMS/GAME_AND_PLAYER_OPTIONS.H"
#include "PORT/GAME_AUDIO.H"
#include "test_check.h"
#include "match_roles.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>
extern double g_tickSeconds;

void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active);
void Player_PlacePlayerForRound(SharedPlayer *player);
void Player_UpdateRunEndPlayer(SharedPlayer *player);
void Player_ResetPlayerForRound(void *actor, s32 character);
void Player_ResetRespawnedPlayer(SharedPlayer *player);
void Player_StartPlayerAnimation(SharedPlayer *player, s32 slot);
void Player_UpdateFragTagSelection(s8 *world);
void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 damageFlags, s32 kind);
void Playerai_ApplyProjectileStatus(void *player, void *projectile);
void Playerai_StartDamageTimer(void *player, float target, float rate, void *source, int tag);
void Playerai_UpdateDamageTimers(void *player, f32 frameStep);
void Playerai_ApplyDamageOverTime(SharedPlayer *player, void *source, f32 frameStep);
void Playerai_ApplyPeriodicDamage(void *player, s32 period, s32 kind);
void Playerai_UpdateHazardDamage(SharedPlayer *player, struct LevelActor *body, f32 frameStep);
void Playerai_UpdateDelayedDamage(SharedPlayer *player, f32 frameStep);
void Playerai_ApplyStun(SharedPlayer *player, f32 amount);
void Player_AddSlowMotion(void *player, f32 amount);
void Player_GiveAmmoWithMessage(SharedPlayer *player, s32 type, s32 amount);
int Player_GetAmmoCapacity(SharedPlayer *player, int slot);
void *Playerai_FindNearestPlayer(void *world, CVector3 point);
void *Playerai_FindNearestLivePlayer(CPlayerPool *world, CVector3 point, void *excluded);
void *Playerai_FindNearestForceMarker(CPlayerPool *world, void *position);
extern int g_playerHitCounts[];
extern int g_playerCountedShots[];

enum { MAX_PLAYERS = 8, FULL_HEALTH = 100 * 256, CAPACITY = 200, TICKS = 48, FLIP_TICKS = 260 };

static _Alignas(
    16) unsigned char s_arena[MAX_PLAYERS * (sizeof(SharedPlayer) + sizeof(AiController))];
static void *s_arenaHandle;
static GameplayCamera s_cameras[MAX_PLAYERS];
static _Alignas(16) unsigned char s_definition[512];
static _Alignas(16) unsigned char s_controller[4096];
static WeaponRecord s_weapon;
static union {
    LevelActor actor;
    Shared_Particle particle;
} s_shot;
static unsigned char s_searchNode[256];
static uint64_t s_digest;
static uint32_t s_random;
static s32 s_cameraCount;
static int s_deaths;
static int s_respawns;

static void mix(const void *bytes, size_t size) {
    const unsigned char *at = bytes;
    for (size_t i = 0; i < size; i++)
        s_digest = (s_digest ^ at[i]) * UINT64_C(1099511628211);
}

static void mix_int(int64_t value) {
    mix(&value, sizeof value);
}

static void mix_float(float value) {
    mix(&value, sizeof value);
}

static SharedPlayer *pool_players(void) {
    return (SharedPlayer *)g_gameSession.menu[0].m_Players;
}

static int seat_of(const void *player) {
    return player == nullptr ? -1 : (int)((const SharedPlayer *)player - pool_players());
}

static void heard(int event, int64_t first, int64_t second) {
    mix_int(event);
    mix_int(first);
    mix_int(second);
}

static uint32_t draw(void) {
    s_random = (s_random * 1103515245U) + 12345U;
    return (s_random >> 8U) & 0x7FFFU;
}

int Graphu64_NextRandom(void) {
    return (int)draw();
}
s32 Graphu64_NextEventRandom(void) {
    return (s32)draw();
}
f32 Graphu64_RandomFloat(f32 limit) {
    return limit * ((f32)draw() / 32768.0F);
}

uint32_t G_SoundFlat(uint32_t cue) {
    heard(1, cue, 0);
    return 0;
}

uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)owner;
    heard(2, cue, 0);
    mix_float(position.x);
    mix_float(position.z);
    return 0;
}

bool G_SoundPlaying(uint32_t cue) {
    (void)cue;
    return false;
}

void G_SoundStop(uint32_t voice) {
    (void)voice;
}
void G_MusicPlay(uint32_t track) {
    heard(3, track, 0);
}
int Cinema_IsSequenceActive(void) {
    return 0;
}
int Cinema_IsSequenceInWindow(void) {
    return 0;
}

s32 Player_SetPlayerState(SharedPlayer *player, void *stateContext, s32 state) {
    (void)stateContext;
    player->actionState = (s16)state;
    heard(4, seat_of(player), state);
    return 1;
}

s32 Actor_RequestActorState(void *actor, void *stateController, s32 action) {
    (void)actor;
    (void)stateController;
    heard(5, action, 0);
    return 1;
}

void Player_PlacePlayerAtSpawnPoint(SharedPlayer *player, s32 model, s32 scale, s32 reset) {
    heard(6, seat_of(player), model);
    heard(7, scale, reset);
}

void *Scene_FindActorDefinition(Shared_World *world, s32 selection, s32 modelKind) {
    (void)world;
    heard(8, selection, modelKind);
    return s_definition;
}

void Scene_ChangeInstanceModel(Shared_World *world, void *actor, s32 model, s32 animation) {
    (void)world;
    (void)actor;
    heard(9, model, animation);
}

void Gsky_StartFade(GameplayCamera *view, s32 red, s32 green, s32 blue, s32 mode, s32 alpha,
                    s32 duration, s32 delay) {
    (void)view;
    heard(10, red, green);
    heard(11, blue, mode);
    heard(12, alpha, duration);
    heard(13, delay, 0);
}

void Gsky_StartEmitter(void *emitter, f32, f32, f32, f32, s32 value, CVector3 position) {
    (void)emitter;
    heard(14, value, 0);
    mix_float(position.x);
    mix_float(position.z);
}

void Gsky_SetDamageEffect(void *view, signed char intensity, signed char delay) {
    (void)view;
    heard(15, intensity, delay);
}

void CScene_StartEventClips(Shared_World *scene, void *resource, s32 group, CVector3 position,
                            f32 first, f32 second) {
    (void)scene;
    (void)resource;
    (void)position;
    heard(16, group, 0);
    mix_float(first);
    mix_float(second);
}

s32 Playerai_SelectCharacterSound(SharedPlayer *player, s32 base) {
    return base + seat_of(player);
}

void Playerai_HandlePlayerDeath(SharedPlayer *player, void *attacker, s32 damageFlags, s32 state) {
    (void)attacker;
    s_deaths++;
    heard(17, seat_of(player), damageFlags);
    heard(18, state, 0);
}

void *Portal_FindSearchNode(void *graph, s32 node) {
    (void)graph;
    (void)node;
    return s_searchNode;
}

void Particle_RetireOwnedActors(void *pool, void *owner) {
    (void)pool;
    heard(19, seat_of(owner), 0);
}

void Particle_ReleaseOwnerListOneEffects(void *pool, void *owner) {
    (void)pool;
    (void)owner;
}

void Player_StartSourceEffect(void *actor, void *source) {
    heard(20, seat_of(actor), seat_of(source));
}

void Playerai_PostMessageHistoryEntry(SharedPlayer *player, char *message, f32 time) {
    heard(22, seat_of(player), 0);
    mix(message, strlen(message));
    mix_float(time);
}

const char *Weapon_GetIndexedTableValue(int index) {
    (void)index;
    return "round";
}

void **Cache_AllocateResource(void *cache, int size, int tag, const char *name) {
    (void)cache;
    (void)tag;
    (void)name;
    Test_Check(size > 0 && (size_t)size <= sizeof s_arena, "the pool fits the test arena");
    s_arenaHandle = s_arena;
    return &s_arenaHandle;
}

void Cache_DrainAndCompactResources(s32 cache) {
    (void)cache;
}
void Control_SetControllerMode(s32 mode) {
    (void)mode;
}
void Control_SetProfileMode(void *controller, int mode) {
    (void)controller;
    heard(23, mode, 0);
}
s32 Control_IsSnapshotActive(void) {
    return 0;
}
int IsModeThirteen(void) {
    return 0;
}
void ContPad_InitControllerInput(void *input, void *attributes) {
    (void)input;
    (void)attributes;
}
void Scaled_InitPlayerState(int *state, void *player) {
    (void)state;
    (void)player;
}
void Nav_ResetPlayerState(void *state) {
    (void)state;
}
void ItemMenu_ResetEntries(void *menu) {
    (void)menu;
}
void TeamSelect_ResetWeaponWheel(void *wheel) {
    (void)wheel;
}
int Weapon_HoldPinned(void *player) {
    (void)player;
    return 0;
}

void *Pools_RecycleModel(void *pool) {
    (void)pool;
    Test_Check(s_cameraCount < MAX_PLAYERS * 4, "a camera is asked for once a reset");
    return &s_cameras[s_cameraCount++ % MAX_PLAYERS];
}

void Achieve_ApplyPlayerOptionOverrides(SharedPlayer *player) {
    const int seat = seat_of(player);
    player->slots[1 + seat].kind = 1;
    player->slots[1 + seat].category = 1;
    player->slots[12].kind = 1;
    player->slots[12].category = 3;
}

typedef struct Scenario {
    int players;
    int rate;
    float width;
    float depth;
} Scenario;

static void place(SharedPlayer *player, const Scenario *scenario, int seat) {
    player->actor.position0.x = scenario->width * (float)(((seat * 37) + 13) % 100) / 100.0F;
    player->actor.position0.y = 0.0F;
    player->actor.position0.z = scenario->depth * (float)(((seat * 61) + 7) % 100) / 100.0F;
    player->aimPosition = player->actor.position0;
}

/* Fills everything the units read with one poison byte, then writes what a match start writes. */
static CPlayerPool *start(const Scenario *scenario, int poison) {
    CPlayerPool *pool = &g_gameSession.menu[0];
    memset(s_arena, poison, sizeof s_arena);
    memset(s_cameras, poison, sizeof s_cameras);
    memset(s_definition, poison, sizeof s_definition);
    memset(&s_weapon, poison, sizeof s_weapon);
    memset(&s_shot, poison, sizeof s_shot);
    memset(s_controller, 0, sizeof s_controller);
    memset(s_searchNode, 0, sizeof s_searchNode);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_gameSettings.playerSettings, poison, sizeof g_gameSettings.playerSettings);
    for (size_t i = 0;
         i < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; i++)
        g_gameSettings.playerSettings[i].look = 0;
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    memset(pool, 0, sizeof *pool);
    memset(g_playerHitCounts, 0, 8 * sizeof g_playerHitCounts[0]);
    memset(g_playerCountedShots, 0, 8 * sizeof g_playerCountedShots[0]);
    g_world.frozen = 0;
    g_world.level = 1;
    g_gameSession.simFrozen = 0;
    g_frameElapsedTime = 60.0F / (float)scenario->rate;
    s_digest = UINT64_C(14695981039346656037);
    s_random = (uint32_t)((scenario->players * 1000) + scenario->rate);
    s_cameraCount = 0;

    ((ActorHealthDefinition *)s_definition)->health = 100;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        ((struct Character *)s_definition)->caps[i] = CAPACITY;
    ((ActorDefinitionHeader *)s_definition)->character = 0;
    ((ActorDefinitionHeader *)s_definition)->first = 1;
    ((struct ModelBlend *)s_definition)->height = 1.7F;
    /* A computer player takes its starting weapon from its character. */
    const uint32_t loadout = 1219 + 2;
    memcpy(&s_definition[0x50], &loadout, sizeof loadout);
    s_weapon.states = nullptr;
    s_weapon.update = nullptr;
    for (int i = 0; i < 22; i++)
        g_weaponInfoByType[i] = &s_weapon;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        s_cameras[i].overlay.kind = PLAYER_OVERLAY_NONE;
        s_cameras[i].fadeEnabled = 0;
        s_cameras[i].position.x = scenario->width / (float)(i + 1);
        s_cameras[i].position.y = 1.0F;
        s_cameras[i].position.z = scenario->depth / (float)(i + 2);
    }

    g_gameSettings.local = 1;
    G_RolesEnd();
    for (int i = 0; i < MAX_PLAYERS; i++) {
        CPlayerOptions *options = (CPlayerOptions *)&g_gameSettings.playerSettings[i];
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        options->talsetPosse = 0;
        options->active = 1;
        options->locked = i % 2;
        options->controller = (s8)i;
        options->character = (s8)i;
        options->characterSkin = (s8)i;
        record->enabled = 1;
        record->drawnRack = 0; /* every way of arming a seat writes it */
        record->rank = i % 2;
        record->team = i % 3;
        record->variant = 0;
        record->controlMode = 0;
        record->partner = 0; /* character select writes it */
        record->stamina = 0; /* each match start clears it */
        record->counted = 0;
        record->score = 0;
        record->total = 0;
        record->resultScore = 0;
        record->unknown02 = 0;
        record->rewardStatistic = 0;
        memset(record->killsNormal, 0, sizeof record->killsNormal);
        memset(record->killsSpecial, 0, sizeof record->killsSpecial);
        memset(record->deathsNormal, 0, sizeof record->deathsNormal);
        memset(record->deathsSpecial, 0, sizeof record->deathsSpecial);
    }

    Player_InitializePlayerPool(pool, scenario->players, 0);
    Test_Check(pool->count == scenario->players && pool->m_ActiveList.count == scenario->players,
               "every seat joins the pool");
    for (int i = 0; i < scenario->players; i++) {
        SharedPlayer *player = &pool_players()[i];
        player->controller = (void *)s_controller;
        player->actor.kind = 1;
        player->actor.flags = (s32)((uint32_t)player->actor.flags | 0x100000U);
        player->actor.model = 0;
        place(player, scenario, i);
    }
    return pool;
}

static void mix_player(const SharedPlayer *player) {
    const Shared_PlayerSettingsRecord *record = (const Shared_PlayerSettingsRecord *)player->record;
    mix_int(player->health);
    mix_int(player->actor.behavior.health);
    mix_int(player->weapon.behavior.health);
    mix_float(player->shield);
    mix_float(player->jumpCooldown);
    mix_float(player->pendingTime);
    mix_float(player->reserve);
    mix_float(player->surfaced);
    mix_float(player->timeScaleCountdown);
    mix_float(player->actor.behavior.cueTimer);
    mix_float(player->actor.position0.x);
    mix_float(player->actor.position0.z);
    mix_float(player->weaponOffset.y);
    mix_float(player->heightDelta);
    for (int i = 0; i < 5; i++) {
        mix_float(player->damageTimers[i].m_FramesRemaining);
        if (player->damageTimers[i].m_FramesRemaining > 0.0F) {
            mix_float(player->damageTimers[i].m_TotalDamage);
            mix_float(player->damageTimers[i].m_DamageIssued);
            mix_int(seat_of(player->damageTimers[i].m_pDamageSource));
        }
    }
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        mix_int(player->ammo[i]);
    for (int i = 0; i < 22; i++) {
        mix_int(player->slots[i].kind);
        mix_int(player->slots[i].category);
    }
    mix_int(player->slot);
    mix_int(player->playerIndex);
    mix_int(player->computerControlled);
    mix_int(player->controlKind);
    mix_int(player->actionState);
    mix_int(player->selectedWeapon);
    mix_int(player->requestedWeapon);
    mix_int(player->runType);
    mix_int(player->fxFlags);
    mix_float(player->periodicSeconds);
    mix_int(player->collisionState);
    mix_int(player->specialState);
    mix_int(player->roundResetWordA);
    mix_int(player->roundResetWordB);
    mix_int(player->killHistoryIndex);
    mix_int(player->score);
    mix_int(seat_of(player->held));
    mix_int(seat_of(player->lastKiller));
    mix_int(G_IsHunted(record));
    mix_int(record->assigned);
    mix_int(record->counted);
    mix_int(record->score);
    mix_int(record->total);
}

static void mix_match(const CPlayerPool *pool) {
    for (int i = 0; i < pool->count; i++)
        mix_player(&pool_players()[i]);
    for (int i = 0; i < 8; i++) {
        mix_int(g_playerHitCounts[i]);
        mix_int(g_playerCountedShots[i]);
    }
    mix_int(g_gameSettings.counters.m_FragTagMode);
    mix_int(g_gameSettings.counters.m_FragTagPlayerChosen);
    mix_int(g_gameSettings.counters.m_FragTagPlayerPos);
    mix_int(g_gameSettings.counters.m_FragTagFlipTimer);
    mix_int(g_gameSettings.counters.m_nBastilleShield);
}

static void shoot(SharedPlayer *victim, SharedPlayer *shooter, s16 type) {
    s_shot.actor.kind = 2;
    s_shot.actor.flags = 0;
    s_shot.actor.modelIndex = 1000;
    s_shot.actor.position0 = shooter->actor.position0;
    s_shot.particle.owner = shooter;
    s_shot.particle.inst.type = type;
    Playerai_ApplyProjectileStatus(victim, &s_shot);
}

static void fight(CPlayerPool *pool, const Scenario *scenario) {
    static const s16 statuses[] = {1019, 1021, 1022, 1074, 1032, 1049, 297};
    for (int tick = 0; tick < TICKS; tick++) {
        for (int i = 0; i < scenario->players; i++) {
            SharedPlayer *victim = &pool_players()[i];
            SharedPlayer *attacker = &pool_players()[(i + 1) % scenario->players];
            victim->shield = (tick % 11) == 10 ? 1.0F : 0.0F;
            victim->mount = (tick % 7) == 3 ? (void *)s_controller : nullptr;
            switch ((tick + i) % 8) {
            case 0:
                Player_ApplyPlayerDamage(victim, attacker, 7 * 256, 0, -1);
                break;
            case 1:
                shoot(victim, attacker, statuses[(tick / 8) % 7]);
                break;
            case 2:
                Playerai_ApplyStun(victim, 2.5F);
                Playerai_StartDamageTimer(victim, 512.0F, 0.5F, attacker, 0);
                break;
            case 3:
                Player_GiveAmmoWithMessage(victim, tick % 3, 1 + (tick % 5) * 60);
                Playerai_ApplyPeriodicDamage(victim, 5, 27);
                break;
            case 4:
                victim->pendingTime = 1.0F;
                victim->parent = attacker;
                Playerai_UpdateDelayedDamage(victim, g_frameElapsedTime);
                break;
            case 5:
                victim->held = attacker;
                victim->actor.behavior.cueTimer = g_frameElapsedTime * (float)(1 + (tick % 2));
                Playerai_UpdateHazardDamage(victim, &victim->actor, g_frameElapsedTime);
                break;
            case 6:
                victim->surfaced = 299;
                Playerai_ApplyDamageOverTime(victim, attacker, g_frameElapsedTime);
                Player_AddSlowMotion(victim, 1.0F);
                break;
            default:
                shoot(victim, attacker, statuses[tick % 7]);
                break;
            }
            Playerai_UpdateDamageTimers(victim, g_frameElapsedTime);
            if (victim->health == 0 && (tick % 4) == 3) {
                Player_ResetRespawnedPlayer(victim);
                s_respawns++;
                Test_Check(victim->health == FULL_HEALTH, "a respawn restores full health");
                ((Shared_PlayerSettingsRecord *)victim->record)->counted = 0;
                place(victim, scenario, i);
            }
        }
        mix_match(pool);
    }
}

static void search(CPlayerPool *pool, const Scenario *scenario) {
    const CVector3 points[] = {
        {0.0F, 0.0F, 0.0F},
        {scenario->width, 0.0F, scenario->depth},
        {scenario->width / 2.0F, 0.0F, scenario->depth / 2.0F},
    };
    for (int i = 0; i < scenario->players; i++) {
        pool_players()[i].zoom = (i % 2) == 0 ? 1.0F : 0.0F;
        pool_players()[i].controlKind = 1;
    }
    for (size_t i = 0; i < sizeof points / sizeof points[0]; i++) {
        CVector3 point = points[i];
        mix_int(seat_of(Playerai_FindNearestPlayer(pool, point)));
        mix_int(seat_of(Playerai_FindNearestLivePlayer(pool, point, &pool_players()[0])));
        mix_int(seat_of(Playerai_FindNearestForceMarker(pool, &point)));
    }
}

/* A person with a drawn energy weapon returns with its ammunition, through the respawn a match runs. */
static void drawn_rack_respawn(SharedPlayer *player) {
    static s16 energy[4] = {1, 100, 0, 10};
    Shared_PlayerSettingsRecord *record = (Shared_PlayerSettingsRecord *)player->record;

    Test_Check(player->computerControlled == 0, "the first seat is a person");
    const WeaponRecordClasses classes = s_weapon.classes;
    s_weapon.classes = (WeaponRecordClasses){.weaponClass = energy};
    memset(record->weapons, 0, sizeof record->weapons);
    record->weapons[2] = 1;
    record->drawnRack = 1;
    player->ammo[1] = 0;
    Player_PlacePlayerForRound(player);
    Test_Check(player->ammo[0] == 0 && player->ammo[1] == 100 && player->ammo[2] == 0,
               "a respawn supplies the drawn rack again");
    record->drawnRack = 0;
    s_weapon.classes = classes;
}

static void rounds(CPlayerPool *pool, const Scenario *scenario) {
    for (int i = 0; i < scenario->players; i++) {
        SharedPlayer *player = &pool_players()[i];
        Player_PlacePlayerForRound(player);
        Player_StartPlayerAnimation(player, i);
        Player_UpdateRunEndPlayer(player);
        Player_ResetPlayerForRound(player, (scenario->players - 1) - i);
        Test_Check(player->health == FULL_HEALTH && player->ammo[0] == 50 && player->ammo[1] == 0,
                   "a new round restores health and starting ammunition");
    }
    mix_match(pool);
    drawn_rack_respawn(&pool_players()[0]);
}

static void frag_tag(CPlayerPool *pool, s32 selection) {
    Test_Roles(ROLES_FRAG_TAG);
    g_tickSeconds = 1.0 / 30.0;
    g_gameSettings.counters.m_FragTagLimit = 0;
    g_gameSettings.counters.m_FragTagSelectionType = selection;
    g_gameSettings.counters.m_FragTagMode = 0;
    g_gameSettings.counters.m_FragTagPlayerChosen = 0;
    g_gameSettings.counters.m_nFragTagSkin = selection % 3;
    g_gameSettings.counters.mask = 2560;
    for (int tick = 0; tick < FLIP_TICKS; tick++) {
        Player_UpdateFragTagSelection((s8 *)pool);
        mix_int(g_gameSettings.counters.m_FragTagMode);
    }
    mix_match(pool);
    g_gameSettings.counters.m_FragTagMode = 2;
    for (int tick = 0; tick < FLIP_TICKS; tick++) {
        Player_UpdateFragTagSelection((s8 *)pool);
        mix_int(g_gameSettings.counters.m_FragTagMode);
        mix_int(g_gameSettings.counters.m_FragTagFlipTimer);
    }
    Test_Check(g_gameSettings.counters.m_FragTagMode == 7,
               "a forced flip runs to the end of the selection");
    mix_match(pool);
}

static uint64_t run(const Scenario *scenario, int poison) {
    CPlayerPool *pool = start(scenario, poison);
    mix_match(pool);
    fight(pool, scenario);
    search(pool, scenario);
    rounds(pool, scenario);
    frag_tag(pool, 0);
    frag_tag(pool, 3);
    return s_digest;
}

static SharedPlayer *fresh_pair(void) {
    static const Scenario pair = {2, 60, 1337.0F, 777.0F};
    start(&pair, 0xA5);
    for (int i = 0; i < 2; i++) {
        pool_players()[i].shield = 0.0F;
        pool_players()[i].actionState = 2;
        pool_players()[i].view = nullptr;
        pool_players()[i].computerControlled = 0;
    }
    return pool_players();
}

static void check_damage_rules(void) {
    SharedPlayer *players = fresh_pair();
    Test_Check(players[0].health == FULL_HEALTH, "a pool player starts at full health");
    Player_ApplyPlayerDamage(&players[0], &players[1], 1000, 0, -1);
    Test_Check(players[0].health == FULL_HEALTH - 1000, "damage lowers health by its amount");
    players[0].mount = (void *)s_controller;
    Player_ApplyPlayerDamage(&players[0], &players[1], 1000, 0, -1);
    Test_Check(players[0].health == FULL_HEALTH - 1200, "a mounted player takes one fifth");
    players[0].mount = nullptr;
    players[0].shield = 1.0F;
    Player_ApplyPlayerDamage(&players[0], &players[1], 1000, 0, -1);
    Test_Check(players[0].health == FULL_HEALTH - 1200, "a shield refuses damage");
    players[0].shield = 0.0F;
    s_deaths = 0;
    Player_ApplyPlayerDamage(&players[0], &players[1], FULL_HEALTH * 2, 0, -1);
    Player_ApplyPlayerDamage(&players[0], &players[1], FULL_HEALTH, 0, -1);
    Test_Check(players[0].health == 0 && s_deaths == 1,
               "health stops at zero and a player dies once");

    players = fresh_pair();
    g_gameSettings.counters.enabled = 1;
    g_gameSettings.counters.m_nBastilleShield = 100;
    ((Shared_PlayerSettingsRecord *)players[0].record)->character = 11;
    Player_ApplyPlayerDamage(&players[0], &players[1], 10 * 256, 0, -1);
    Test_Check(players[0].health == FULL_HEALTH && g_gameSettings.counters.m_nBastilleShield == 90,
               "the boss shield takes the damage");

    players = fresh_pair();
    Playerai_ApplyStun(&players[0], 1000.0F);
    Test_Check(players[0].jumpCooldown == 75.0F, "a stun stops at its cap");

    for (int i = 0; i < 6; i++)
        Playerai_StartDamageTimer(&players[0], (float)(i + 1), 1.0F, &players[1], 0);
    for (int i = 0; i < 5; i++)
        Test_Check(players[0].damageTimers[i].m_TotalDamage == (float)(i + 1),
                   "five damage slots fill in order and a sixth is dropped");

    players = fresh_pair();
    players[0].actor.flags = (s32)((uint32_t)players[0].actor.flags | 0x800000U);
    players[0].held = &players[1];
    players[0].actor.behavior.cueTimer = 0.0F;
    Playerai_UpdateHazardDamage(&players[0], &players[0].actor, g_frameElapsedTime);
    Test_Check(players[0].held == nullptr && ((uint32_t)players[0].actor.flags & 0x800000U) == 0 &&
                   players[0].health < FULL_HEALTH,
               "a finished hazard releases its holder and hurts");
    players[0].health = 1;
    players[0].held = &players[1];
    Playerai_UpdateHazardDamage(&players[0], &players[0].actor, g_frameElapsedTime);
    Test_Check(players[0].health == 0 &&
                   ((Shared_PlayerSettingsRecord *)players[0].record)->killsNormal[1] == 1 &&
                   ((Shared_PlayerSettingsRecord *)players[1].record)->deathsNormal[0] == 1,
               "a lethal hazard is credited to its holder");

    players = fresh_pair();
    Test_Check(Player_GetAmmoCapacity(&players[0], -1) == 0, "no ammunition class holds nothing");
    for (int type = 0; type < 3; type++) {
        Test_Check(Player_GetAmmoCapacity(&players[0], type) == CAPACITY,
                   "a capacity comes from the character");
        Player_GiveAmmoWithMessage(&players[0], type, 30000);
        Test_Check(players[0].ammo[type] == CAPACITY, "a grant stops at the capacity");
    }
}

/**
 * Runs the rule checks, then every scenario over three poison bytes.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    static const int counts[] = {1, 2, 4, 8};
    static const int rates[] = {1, 37, 60, 984};
    static const float extents[][2] = {
        {1.0F, 1.0F}, {1337.0F, 777.0F}, {419.0F, 1999.0F}, {20000.0F, 10984.0F}};
    static const int poisons[] = {0xA5, 0x5A, 0xFF};

    check_damage_rules();
    s_deaths = 0;
    s_respawns = 0;
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
        for (size_t r = 0; r < sizeof rates / sizeof rates[0]; r++) {
            for (size_t e = 0; e < sizeof extents / sizeof extents[0]; e++) {
                const Scenario scenario = {counts[c], rates[r], extents[e][0], extents[e][1]};
                const uint64_t first = run(&scenario, poisons[0]);
                for (size_t p = 1; p < sizeof poisons / sizeof poisons[0]; p++) {
                    if (run(&scenario, poisons[p]) != first) {
                        (void)fprintf(stderr, "players %d, rate %d, extent %zu, poison %d\n",
                                      scenario.players, scenario.rate, e, poisons[p]);
                        Test_Check(false, "a run over other poison leaves the same bits");
                    }
                }
            }
        }
    }
    Test_Check(s_deaths > 0 && s_respawns > 0, "the scenarios reach deaths and respawns");
    puts("player respawn and combat determinism: ok");
    return 0;
}
