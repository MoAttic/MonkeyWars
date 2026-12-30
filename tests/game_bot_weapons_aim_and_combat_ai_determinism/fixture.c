/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui/menu_transition.h"
#include "fixture.h"

#include "COMMON/ACTORREC.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "CAMERA/FADE_AND_COLOR_BLEND_VIEWS.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "renderer/r_fog_range.h"
#include "com_rng.h"

extern void Player_AllocPlayerList(PlayerList *list, int count);
extern void Scaled_InitPlayerState(int *state, void *player);

/* The game globals the units read. */
Shared_Game g_gameSettings;
GameSession g_gameSession;
Shared_World g_world;
CNavData g_navigationGraph;
CCollisionInfo2_t g_particleCollisionProbeResult;
CollisionResult *g_collisionCurrentActor;
WeaponRecord *g_weaponInfoByType[WEAPONS];
extern s32 g_lightingBufferIndex;
char s_playersText[] = "players";
AiBehaviourTable g_playerDefaultBehaviorTable;

BotWorld g_bots;
SharedPlayer *g_bot[BOTS];
AiController *g_brain[BOTS];
BotDefinition g_definition[BOTS];

static Shared_PlayerSettingsRecord settings[BOTS];
static NavigationPoint point;
static void *playerMemory;
static int poison;

void **Cache_AllocateResource(int group, int size, int kind, char *name) {
    (void)group;
    (void)kind;
    (void)name;
    free(playerMemory);
    playerMemory = malloc((size_t)size);
    Test_Check(playerMemory != nullptr, "the player list is allocated");
    memset(playerMemory, poison, (size_t)size);
    return &playerMemory;
}

MenuSweepStage menu_sweep_stage(MenuCover cover) {
    (void)cover;
    return MENU_SWEEP_IDLE;
}

void Bots_Start(BotSetup setup) {
    PlayerList list;
    Test_Check(setup.count > 0 && setup.count <= BOTS, "a supported number of bots");
    poison = setup.fill;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(&g_world, 0, sizeof g_world);
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    memset(&g_bots, 0, sizeof g_bots);
    memset(&point, 0, sizeof point);
    memset(settings, 0, sizeof settings);
    memset(g_definition, 0, sizeof g_definition);
    for (int i = 0; i < BOTS; ++i) {
        g_bot[i] = nullptr;
        g_brain[i] = nullptr;
    }
    g_lightingBufferIndex = 0;
    g_bots.routeRelation = 1;
    g_bots.clearance = 1000.0f;
    g_bots.maxHealth = 100 * HEALTH_UNIT;
    g_bots.weaponAmmo = 50;
    g_bots.ammoCapacity = 100;

    memset(&g_playerDefaultBehaviorTable, 0, sizeof g_playerDefaultBehaviorTable);
    for (int i = 0; i < 14; ++i)
        g_playerDefaultBehaviorTable.entries[i].id = i;
    g_playerDefaultBehaviorTable.entries[14].id = -1;

    Com_RngReseed(setup.seed);
    Player_AllocPlayerList(&list, setup.count);
    for (int i = 0; i < setup.count; ++i) {
        SharedPlayer *bot = &((SharedPlayer *)list.players)[i];
        g_bot[i] = bot;
        g_brain[i] = bot->aiController;
        settings[i].team = (u8)setup.difficulty;
        settings[i].rank = (u8)i;
        bot->record = &settings[i];
        bot->computerControlled = 1;
        bot->playerIndex = i;
        bot->health = g_bots.maxHealth;
        bot->actor.behavior.animation = bot;
        bot->actor.definition = &g_definition[i];
        bot->actor.flags = 0x300000;
        bot->weapon.behavior.fireMode = PRIMARY;
        AiCharacterDefinition *character = (AiCharacterDefinition *)&g_definition[i];
        character->aggression = 50.0f;
        character->engagement = 50.0f;
        character->attackRange = 100.0f;
        character->characterSetting = 50.0f;
        Scaled_InitPlayerState((int *)g_brain[i], bot);
    }
}

void Bots_Place(int bot, f32 x, f32 z) {
    g_bot[bot]->actor.position0.x = x;
    g_bot[bot]->actor.position0.z = z;
}

void Bots_Engage(int bot, int target) {
    g_brain[bot]->target = g_bot[target];
    g_brain[bot]->targetPosition = g_bot[target]->actor.position0;
}

[[gnu::noinline]] void Bots_ScrubStack(int fill) {
    /* Called through a volatile pointer so the writes to the dead array stay. */
    static void *(*volatile scrub)(void *, int, size_t) = memset;
    unsigned char area[16384];
    scrub(area, fill, sizeof area);
}

uint64_t Bots_Hash(uint64_t hash, const void *data, size_t size) {
    const unsigned char *bytes = data;
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * UINT64_C(0x100000001B3);
    return hash;
}

/* The index of the player a brain points at, or -1. */
static int bot_index(const void *player) {
    for (int i = 0; i < BOTS; ++i)
        if (player != nullptr && player == g_bot[i])
            return i;
    return -1;
}

uint64_t Bots_Digest(uint64_t hash, int bot) {
    const AiController *brain = g_brain[bot];
    const SharedPlayer *player = g_bot[bot];
    const int target = bot_index(brain->target);
    BOTS_HASH(hash, target);
    BOTS_HASH(hash, brain->state);
    BOTS_HASH(hash, brain->combat);
    BOTS_HASH(hash, brain->fireRequested);
    BOTS_HASH(hash, brain->actionFlagFrames);
    BOTS_HASH(hash, brain->aim);
    BOTS_HASH(hash, brain->speed);
    BOTS_HASH(hash, brain->targetPosition);
    BOTS_HASH(hash, brain->distance);
    BOTS_HASH(hash, brain->timer);
    BOTS_HASH(hash, brain->pattern);
    BOTS_HASH(hash, brain->distance2E0);
    BOTS_HASH(hash, brain->actionDelay);
    BOTS_HASH(hash, brain->actionDuration);
    BOTS_HASH(hash, brain->alternateCountdown);
    BOTS_HASH(hash, brain->frames);
    BOTS_HASH(hash, brain->visible);
    BOTS_HASH(hash, brain->jumpTimer);
    BOTS_HASH(hash, brain->candidateCount);
    BOTS_HASH(hash, brain->candidateAccepted);
    BOTS_HASH(hash, brain->candidateDistances);
    BOTS_HASH(hash, player->strafe);
    BOTS_HASH(hash, player->liftInput);
    BOTS_HASH(hash, player->stick);
    BOTS_HASH(hash, player->pitchInput);
    BOTS_HASH(hash, player->actionFlags);
    BOTS_HASH(hash, player->requestedWeapon);
    BOTS_HASH(hash, player->actor.yaw);
    BOTS_HASH(hash, player->actor.position0);
    return hash;
}

/* The edges of the AI units. */

void Nav_RunBehaviorHandler(void *brain) {
    (void)brain;
}

void Wheel_MeasureWheelClearance(SharedPlayer *player, s32 sector) {
    ((AiController *)player->aiController)->clearance[sector] = g_bots.clearance;
}

s32 CCollision_SweepPoint(void *actor, CVector3 from, CVector3 to, void *info) {
    static CollisionResult wall;
    (void)actor;
    (void)from;
    (void)to;
    (void)info;
    ++g_bots.sweeps;
    g_collisionCurrentActor = &wall;
    return g_bots.lineOfSightBlocked;
}

const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world, const u16 *index) {
    static ColorBlendRecord region;
    (void)world;
    (void)index;
    region.a = g_bots.farPlane;
    return g_bots.farPlane > 0.0f ? (const Shared_Surface *)&region : nullptr;
}

float R_FogVisibleRange(float fog_start, float near_clip, float far_clip) {
    (void)fog_start;
    (void)near_clip;
    return g_bots.fogRange > 0.0f ? fminf(g_bots.fogRange, far_clip) : far_clip;
}

s32 Route_GetRouteRelation(void *graph, s32 from, s32 to) {
    (void)graph;
    (void)from;
    (void)to;
    return g_bots.routeRelation;
}

void *Portal_GetGraphPoint(void *graph, s32 index) {
    (void)graph;
    (void)index;
    return &point;
}

void Nav_SteerAlongRoute(AiController *brain) {
    (void)brain;
    ++g_bots.steeredAlongRoute;
}

void Nav_UpdatePlayerSteering(AiController *brain) {
    (void)brain;
}

SharedPlayer *Playerai_GetPlayerByIndex(void *pool, u32 index) {
    (void)pool;
    return index < BOTS ? g_bot[index] : nullptr;
}

void Player_GetPlayerViewTranslation(void *player, f32 *origin) {
    const SharedPlayer *actor = player;
    origin[0] = actor->actor.position0.x;
    origin[1] = actor->actor.position0.y + 100.0f;
    origin[2] = actor->actor.position0.z;
}

s32 Particle_CountOwnerListOneEffects(char *pool, SharedPlayer *player) {
    (void)pool;
    (void)player;
    return g_bots.effects;
}

void Particle_AverageOwnerEffectPositions(void *pool, void *owner, CVector3 *average) {
    (void)pool;
    (void)owner;
    *average = g_bots.effectCentre;
}

void Particle_FindNearestForeignEffectDistance(void *pool, void *actor, f32 *distance) {
    (void)pool;
    (void)actor;
    *distance = g_bots.foreignEffect;
}

s32 Player_GetMaxHealth(void *player) {
    (void)player;
    return g_bots.maxHealth;
}

s16 Playerai_GetWeaponAmmo(void *player, int weapon) {
    (void)player;
    (void)weapon;
    return (s16)g_bots.weaponAmmo;
}

s16 Playerai_GetWeaponClassId(void *player, int weapon) {
    (void)player;
    (void)weapon;
    return 0;
}

int Player_GetAmmoCapacity(SharedPlayer *player, int type) {
    (void)player;
    (void)type;
    return g_bots.ammoCapacity;
}

void *Playerai_FindPlayerWithMarker(char *pool) {
    (void)pool;
    return nullptr;
}

s32 Nav_ShouldSeekUnclaimedTeamMarker(void *brain) {
    (void)brain;
    return 0;
}

s32 Nav_GetWeaponPickupGoalClass(void *brain) {
    (void)brain;
    return 6;
}

/* No mode runs here, so the player chooses the weapon. */
int G_GameModeWeapon(const void *record);
int G_GameModeWeapon(const void *record) {
    (void)record;
    return -1;
}
int Runner_PinnedWeapon(const void *record) {
    (void)record;
    return -1;
}

void Random_NoteRunnerWeapon(const void *record, s32 weapon, const char *name) {
    (void)record;
    (void)weapon;
    (void)name;
}

/* The pack of a launched projectile: one effect record under key 302 and its motion numbers. */
static union {
    BallisticResourceKeys keys;
    u32 words[3];
} packKeys;
static struct {
    s32 tag, count;
    EffectEntry entry;
} packRecords;
static BallisticParams packParams;

void *GetPackSection(void *table, s32 index) {
    (void)table;
    packKeys.keys.count = 1;
    packKeys.keys.keys[0] = 302;
    packParams.gravityLo = 1;
    packParams.speedLo = 2;
    if (index == 0)
        return &packParams;
    if (index == 1)
        return &packKeys;
    return &packRecords;
}

s32 Defs_FindSortedGroupRange(u32 *groups, s32 count, u32 group, s32 *first, s32 *last) {
    (void)groups;
    (void)count;
    *first = *last = 0;
    return group == 302;
}

/* The packed ranges the parameters name: 1 is the gravity, 2 the speed. */
f32 Rumble_SamplePackedFloatRange(s32 range) {
    return range == 2 ? g_bots.speed : g_bots.gravity;
}
