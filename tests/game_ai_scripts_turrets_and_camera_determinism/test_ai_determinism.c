/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bots and turrets take the same decisions on every run: the route search, the seeded roam and
 * patrol goals, the turret scan and tracking, the ballistic aim search, the weapon pick and the
 * stun and damage timers. The real units run. The collision world, the pack sections and the
 * effects they start are fakes. */
#include "COMMON/ACTORREC.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/OBJ.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "determinism.h"
#include "qcommon/com_rng.h"

extern CNavData g_navigationGraph;
extern float g_frameElapsedTime;
extern void Portal_ResetSearchState(CNavData *graph);
extern void Route_ClearGoalList(void *graph);
extern void Route_SearchPathByKey(void *graph, s32 key);
extern void Route_ReconstructSearchPath(void *graph, s32 *output, s32 count);
extern void Nav_AddGoalNode(CNavData *graph, int id);
extern void Nav_ChooseNewRoamingGoal(void *controller);
extern void Nav_UpdatePatrolRoute(SharedPlayer *player);
extern s32 Turret_TrackTarget(void *actor, struct Dest *rider);
extern s32 Nav_RefineBallisticAim(AiController *brain);
extern void Nav_SelectAvailableWeapon(AiController *brain, s32 *ammo);
extern void Playerai_ApplyStun(SharedPlayer *player, f32 amount);
extern void Playerai_ApplyDamageOverTime(SharedPlayer *player, void *source, f32 frameStep);
extern void Playerai_UpdateDelayedDamage(SharedPlayer *player, f32 frameStep);

enum { SIDE = 6, NODES = SIDE * SIDE, LINKS = 2 * SIDE * (SIDE - 1), ROUTE = 8, TICKS = 40 };
enum { TWO_WAY = 1, BLOCKED_NODE = 0x400, TARGETS = 3, TURRET_KIND = 1036, WEAPONS = 22 };

static struct {
    s32 stride, count;
    NavigationPoint records[NODES];
} points;
static struct {
    s32 stride, count;
    NavigationPortal records[LINKS];
} links;
static NavigationSearchNode nodes[NODES];
static SharedPlayer bot, targets[TARGETS];
static AiController brain;
static Digest *recording;

/* The effects the units start. */
void Nav_SteerAlongRoute(AiController *controller) {
    (void)controller;
}
void Nav_RunBehaviorHandler(AiController *controller) {
    (void)controller;
}
void Nav_UpdatePlayerSteering(AiController *controller) {
    (void)controller;
}
void *Scaled_GetControllerPosition(AiController *controller) {
    return &points.records[controller->current].position;
}
f32 Gobjinst_GetActorHeight(void *player) {
    (void)player;
    return 100.0f;
}
s32 CCollision_SweepPoint(SharedPlayer *actor, CVector3 from, CVector3 to, char *result) {
    (void)actor;
    (void)result;
    Digest_Bytes(recording, &from, sizeof from);
    Digest_Bytes(recording, &to, sizeof to);
    return 0;
}
void Barrel_SetLoopingSound(void *actor, void *state, s32 sound) {
    (void)actor;
    (void)state;
    Digest_S32(recording, sound);
}
void Barrel_StopActorLoopingSound(void *actor, void *state) {
    (void)actor;
    (void)state;
    Digest_S32(recording, 0);
}
s32 Actor_RequestActorState(void *actor, void *state, s32 action) {
    (void)actor;
    (void)state;
    Digest_S32(recording, action);
    return 1;
}
s32 Playerai_PlayerHasAmmoForWeapon(SharedPlayer *player, s32 weapon) {
    (void)player;
    return weapon % 5 != 4;
}
s32 Particle_CountOwnerListOneEffects(char *pool, SharedPlayer *player) {
    (void)pool;
    (void)player;
    return 0;
}
void Player_ApplyPlayerDamage(void *player, void *attacker, s32 amount, s32 flags, s32 kind) {
    (void)attacker;
    (void)flags;
    SharedPlayer *hurt = player;
    hurt->health = (s32)((u32)hurt->health - (u32)amount);
    Digest_S32(recording, amount);
    Digest_S32(recording, kind);
}
void Barrel_FillDamagePacket(CDamageInfo *packet, void *source, s32 damage, f32 radius, s32 flags,
                             void *shield) {
    (void)packet;
    (void)source;
    (void)shield;
    Digest_S32(recording, damage);
    Digest_F32(recording, radius);
    Digest_S32(recording, flags);
}
void Playerai_ApplyDamagePacket(struct LevelActor *actor, struct Dest *behavior,
                                struct CDamageInfo_t *damage) {
    (void)actor;
    (void)behavior;
    (void)damage;
}

/* The pack of one projectile: its key, its record and its speed and gravity. */
static struct {
    s32 tag, count;
    u32 key;
} keys = {.count = 1, .key = 302};
static struct {
    s32 tag, count;
    EffectEntry entry;
} records = {.count = 1};
static BallisticParams params = {.gravityHi = 1, .speedHi = 2};
static float muzzle_speed;

void *GetPackSection(void *table, s32 index) {
    (void)table;
    return index == 1 ? (void *)&keys : index == 2 ? (void *)&records : (void *)&params;
}
f32 Rumble_SamplePackedFloatRange(s32 packed) {
    return (u32)packed == (2u << 16u) ? muzzle_speed : -2000.0f;
}

static u32 seed_of(const DetConfig *config) {
    return (u32)config->width * 31u + (u32)config->height;
}

/** A square grid of nodes, spaced by the surface size, with one node in seven blocked for roaming.
 */
static void build_grid(const DetConfig *config) {
    const float step_x = 10.0f + (float)config->width / 16.0f;
    const float step_z = 10.0f + (float)config->height / 16.0f;
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    memset(nodes, 0, sizeof nodes);
    points.stride = (s32)sizeof points.records[0];
    points.count = NODES;
    links.stride = (s32)sizeof links.records[0];
    links.count = 0;
    for (int i = 0; i < NODES; ++i) {
        const u32 blocked = i % 7 == 3 ? (u32)BLOCKED_NODE << 16u : 0u;
        const int column = i % SIDE;
        const int row = i / SIDE;
        points.records[i] =
            (NavigationPoint){{step_x * (float)column, 0.0f, step_z * (float)row}, blocked};
        nodes[i].key = i;
        nodes[i].next = i + 1 < NODES ? &nodes[i + 1] : nullptr;
        if (i % SIDE + 1 < SIDE)
            links.records[links.count++] = (NavigationPortal){(u16)i, (u16)(i + 1), TWO_WAY};
        if (i + SIDE < NODES)
            links.records[links.count++] = (NavigationPortal){(u16)i, (u16)(i + SIDE), TWO_WAY};
    }
    g_navigationGraph.points = &points;
    g_navigationGraph.m_pusNavLinks = &links;
    g_navigationGraph.m_nNavNodes = NODES;
    g_navigationGraph.m_nNavLinks = links.count;
    g_navigationGraph.nodes = nodes;
}

static void paths(const DetConfig *config, Digest *digest) {
    build_grid(config);
    for (int start = 0; start < NODES; start += 3) {
        s32 route[ROUTE];
        Portal_ResetSearchState(&g_navigationGraph);
        Route_ClearGoalList(&g_navigationGraph);
        Nav_AddGoalNode(&g_navigationGraph, (start * 11 + config->hz) % NODES);
        Nav_AddGoalNode(&g_navigationGraph, (NODES - 1 - start + config->width) % NODES);
        Route_SearchPathByKey(&g_navigationGraph, start);
        Route_ReconstructSearchPath(&g_navigationGraph, route, ROUTE);
        Digest_S32(digest, g_navigationGraph.result);
        Digest_Bytes(digest, route, sizeof route);
    }
}

static void roam_and_patrol(const DetConfig *config, Digest *digest) {
    static s32 route_count;

    build_grid(config);
    memset(&brain, 0, sizeof brain);
    memset(&bot, 0, sizeof bot);
    memset(&g_world, 0, sizeof g_world);
    route_count = 0;
    g_world.routeCount = (void *)&route_count;
    brain.player = &bot;
    bot.aiController = &brain;
    bot.actor.behavior.animation = &bot;
    Com_RngReseed(seed_of(config) + (uint64_t)config->hz);

    for (int tick = 0; tick < TICKS; ++tick) {
        Nav_ChooseNewRoamingGoal(&brain);
        Digest_S32(digest, brain.goal);
        Digest_S32(digest, brain.mode);
    }
    brain.patrolRoute = -1;
    for (int tick = 0; tick < TICKS; ++tick) {
        brain.current = brain.mode < 0 ? 0 : brain.mode;
        Nav_UpdatePatrolRoute(&bot);
        Digest_S32(digest, brain.mode);
        Digest_S32(digest, brain.patrolRoute);
    }
}

/** A turret scans three players that walk past it, and turns and pitches toward the nearest. */
static void turret(const DetConfig *config, Digest *digest) {
    static struct NavigationTrack track;
    static SharedPlayer gun;
    static SharedPlayer owner;

    memset(&track, 0, sizeof track);
    memset(&gun, 0, sizeof gun);
    memset(&owner, 0, sizeof owner);
    memset(targets, 0, sizeof targets);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    track.segment = (CTurretIntelligence){.rate = 0.05f,
                                          .limit = 2.0f,
                                          .m_SightRadius = 4000.0f,
                                          .range = 3000.0f,
                                          .m_FireAngle = 0.5f,
                                          .segmentRadius = 40.0f,
                                          .segmentLength = 8.0f,
                                          .segmentAngle = 0.3f,
                                          .m_TargetVisibleMotionType = 2,
                                          .m_TargetNotVisibleMotionType = 1};
    gun.actor.type = TURRET_KIND;
    gun.actor.definition = &track;
    gun.actor.behavior.animation = &owner;
    gun.actor.behavior.tilt.y = 1.0f;
    for (int i = 0; i < TARGETS; ++i) {
        targets[i].health = 100;
        targets[i].next = i + 1 < TARGETS ? &targets[i + 1] : nullptr;
    }
    g_transientPlayerList = targets;
    g_frameElapsedTime = Det_FrameTime(config);
    recording = digest;

    int locked = 0;
    for (int tick = 0; tick < TICKS; ++tick) {
        const float time = (float)tick / (float)config->hz;
        for (int i = 0; i < TARGETS; ++i)
            targets[i].actor.position0 = (CVector3){
                (float)(config->width % 1000) - 300.0f * (float)i + 50.0f * time, 20.0f * (float)i,
                100.0f + (float)(config->height % 2000) - 10.0f * (float)tick};
        Digest_S32(digest, Turret_TrackTarget(&gun, &gun.actor.behavior));
        Digest_F32(digest, gun.actor.yaw);
        Digest_F32(digest, gun.actor.behavior.pitch);
        Digest_F32(digest, gun.actor.behavior.cueTimer);
        Digest_F32(digest, gun.actor.behavior.charge);
        Digest_S32(digest,
                   gun.actor.behavior.anchorTarget
                       ? (int32_t)((SharedPlayer *)gun.actor.behavior.anchorTarget - targets)
                       : -1);
        locked += gun.actor.behavior.anchorTarget != nullptr;
    }
    Test_Check(locked > 0, "the turret scan locks a target");
    g_transientPlayerList = nullptr;
}

/** Every trajectory kind searches its launch angle toward a target set by the surface size. */
static void aim(const DetConfig *config, Digest *digest) {
    static const int weapons[] = {0, 6, 8, 9, 10, 12};

    memset(&g_world, 0, sizeof g_world);
    g_world.batchSlotPool.resource = (void *)&keys;
    recording = digest;
    muzzle_speed = 1500.0f + (float)(config->hz * 3);
    for (size_t i = 0; i < sizeof weapons / sizeof weapons[0]; ++i) {
        memset(&brain, 0, sizeof brain);
        memset(&bot, 0, sizeof bot);
        brain.player = &bot;
        bot.selectedWeapon = (s16)weapons[i];
        brain.targetPosition =
            (CVector3){(float)(config->width % 900), (float)(config->height % 300) - 50.0f, 400.0f};
        int done = 0;
        for (int step = 0; step < TICKS && !done; ++step) {
            done = Nav_RefineBallisticAim(&brain);
            Digest_S32(digest, brain.trajectoryInitialized);
            Digest_F32(digest, brain.targetPitch);
            Digest_F32(digest, brain.initialPitch);
            Digest_F32(digest, brain.pitchDelta);
        }
        Test_Check(done, "the aim search ends");
    }
}

static void weapon_pick(const DetConfig *config, Digest *digest) {
    static WeaponRecord weapons[WEAPONS];
    static s16 classes[WEAPONS];
    static struct Model model;
    static Shared_PlayerSettingsRecord record;

    memset(&brain, 0, sizeof brain);
    memset(&bot, 0, sizeof bot);
    memset(&model, 0, sizeof model);
    memset(&record, 0, sizeof record);
    for (int i = 0; i < WEAPONS; ++i) {
        classes[i] = (s16)(i % 3);
        weapons[i].classes.weaponClass = &classes[i];
        g_weaponInfoByType[i] = &weapons[i];
    }
    brain.player = &bot;
    bot.computerControlled = 1;
    bot.record = &record;
    bot.actor.definition = &model;
    Com_RngReseed(seed_of(config) + (uint64_t)config->hz);

    for (int tick = 0; tick < TICKS; ++tick) {
        s32 carried[8];
        for (int i = 0; i < 8; ++i) {
            model.slots[i] = 1219 + (tick + i * 3 + config->width) % WEAPONS;
            carried[i] = (tick + i + config->height) % 3 != 0;
        }
        record.team = tick % 4;
        Nav_SelectAvailableWeapon(&brain, carried);
        Digest_S32(digest, bot.requestedWeapon);
        bot.selectedWeapon = bot.requestedWeapon;
    }
}

/** Stun, damage over time and a delayed hit, ticked at the rate until the delayed hit has landed.
 */
static void damage(const DetConfig *config, Digest *digest) {
    static Shared_PlayerSettingsRecord record;

    memset(&bot, 0, sizeof bot);
    memset(&record, 0, sizeof record);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    bot.record = &record;
    bot.health = 150 * 256;
    bot.pendingTime = 30.0f + (float)(config->width % 90);
    g_frameElapsedTime = Det_FrameTime(config);
    recording = digest;

    for (int tick = 0; tick < 600; ++tick) {
        if (tick % 50 == 0)
            Playerai_ApplyStun(&bot, 0.5f + (float)(config->height % 4));
        Playerai_ApplyDamageOverTime(&bot, nullptr, g_frameElapsedTime);
        Playerai_UpdateDelayedDamage(&bot, g_frameElapsedTime);
        Digest_F32(digest, bot.jumpCooldown);
        Digest_S32(digest, bot.health);
        Digest_F32(digest, bot.surfaced);
        Digest_F32(digest, bot.pendingTime);
    }
}

int main(void) {
    Det_Check("paths", paths, DET_SIZES);
    Det_Check("roam_and_patrol", roam_and_patrol, DET_CONFIGS / 2);
    Det_Check("turret", turret, DET_CONFIGS / 2);
    Det_Check("ballistic_aim", aim, DET_SIZES);
    Det_Check("weapon_pick", weapon_pick, DET_CONFIGS / 2);
    Det_Check("damage", damage, DET_RATES);
    (void)puts("game_determinism_ai: ok");
    return 0;
}
