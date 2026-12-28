/* SPDX-License-Identifier: GPL-3.0-or-later */
/* AI and player units under stress: nearest player search with hostile positions, stun amounts, the
 * climbing, wading and floating states at odd frame steps, impact slots
 * and weighted animation picks. The calls each unit makes are stood in
 * for here. */
#include "COMMON/ACTOR_HEADER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

extern void *Playerai_FindNearestPlayer(void *world, CVector3 point);
extern void *Playerai_FindNearestLivePlayer(CPlayerPool *pool, CVector3 point, void *excluded);
extern s32 Playerai_CountLocalActivePlayers(CPlayerPool *pool);
extern void Playerai_SetAllPlayerShields(char *pool, f32 scale);
extern f32 Playerai_GetSequenceFade(SharedPlayer *player);
extern int Playerai_IsHealthBelowThreshold(struct SharedPlayer *player, s32 unused);
extern void Playerai_ApplyStun(SharedPlayer *player, f32 amount);
extern void Player_UpdateSwimmingState(SharedPlayer *player, struct LevelActor *body, f32 frameStep);
extern void Player_UpdateWadingState(SharedPlayer *player, LevelActor *body, f32 frameStep);
extern void Player_UpdateFloatingState(SharedPlayer *player, LevelActor *body, f32 frameStep);
extern s32 Barrel_GetImpactSlot(void *actor);
extern s32 Cbarrel_SelectWeightedAnimation(void *owner, s32 unused, struct IntPair *table,
                                           s32 flags);
extern f32 g_playerDamageTimerDurationScale;

enum { CROWD = 64 };

static s32 s_state, s_states, s_motion, s_sounds, s_requests, s_action;
static s32 s_missing_below, s_random;

s32 Player_SetPlayerState(SharedPlayer *player, void *body, s32 state) {
    (void)player;
    (void)body;
    s_state = state;
    ++s_states;
    return 1;
}
uint32_t G_SoundAt(uint32_t cue, CVector3 position, intptr_t owner) {
    (void)cue;
    (void)position;
    (void)owner;
    ++s_sounds;
    return 0;
}
s32 Actor_RequestActorState(void *actor, void *controller, s32 action) {
    (void)actor;
    (void)controller;
    s_action = action;
    ++s_requests;
    return 1;
}
s32 InstHdr_GetActorMotionState(void *actor) {
    (void)actor;
    return s_motion;
}
void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, char *tuning, f32 frameStep) {
    (void)frameStep;
    (void)player;
    (void)body;
    (void)tuning;
}
void Player_UpdateGroundThrustAndBoost(SharedPlayer *player, LevelActor *body, Tuning *tuning, f32 frameStep) {
    (void)frameStep;
    (void)player;
    (void)body;
    (void)tuning;
}
void Player_UpdateFlyingThrustAndBoost(SharedPlayer *player, LevelActor *body, Tuning *tuning, f32 frameStep) {
    (void)frameStep;
    (void)player;
    (void)body;
    (void)tuning;
}
void TeamSelect_EmptyWeaponWheelHook(void) {}
f32 Graphu64_RandomFloat(f32 range) {
    (void)range;
    return 0.0f;
}
/** Stands in for the shared random draw. */
s32 Graphu64_NextRandom(void) {
    return s_random;
}
/** Animations below the limit are missing. */
s32 Gobjinst_ChooseAnimationVariant(void *owner, s32 animation, s32 variant) {
    (void)owner;
    (void)variant;
    return animation < s_missing_below ? -1 : animation;
}

static SharedPlayer players[CROWD];
static Shared_PlayerSettingsRecord settings[CROWD];
/* A definition with every flag clear, so no state can be left by jumping unless a check sets one.
 */
static union {
    ActorDefinitionHeader header;
    struct Model model;
    unsigned char bytes[256];
} definition;

static SharedPlayer *reset(void) {
    memset(players, 0, sizeof players);
    memset(settings, 0, sizeof settings);
    memset(&definition, 0, sizeof definition);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    for (int i = 0; i < CROWD; i++) {
        players[i].record = &settings[i];
        players[i].actor.definition = &definition;
        players[i].health = 25600;
    }
    s_state = s_states = s_motion = s_sounds = s_requests = s_action = 0;
    s_missing_below = 0;
    g_frameElapsedTime = 1.0f;
    return &players[0];
}

static CPlayerPool link_players(int count) {
    CPlayerPool pool;
    memset(&pool, 0, sizeof pool);
    for (int i = 0; i < count; i++)
        players[i].next = i + 1 < count ? &players[i + 1] : nullptr;
    pool.m_Players = players;
    pool.m_ActiveList.head = count != 0 ? (void *)&players[0] : nullptr;
    pool.m_ActiveList.count = count;
    return pool;
}

static void check_nearest(void) {
    const CVector3 origin = {0.0f, 0.0f, 0.0f};
    reset();
    CPlayerPool pool = link_players(0);
    Test_Check(!Playerai_FindNearestPlayer(&pool, origin) &&
                   !Playerai_FindNearestLivePlayer(&pool, origin, nullptr),
               "nobody is nearest in an empty pool");

    pool = link_players(1);
    players[0].actor.position0.x = 1e-45f;
    Test_Check(Playerai_FindNearestPlayer(&pool, origin) == &players[0],
               "a subnormal offset is found");
    Test_Check(!Playerai_FindNearestLivePlayer(&pool, origin, &players[0]),
               "the excluded one is skipped");

    static const float hostile[] = {NAN, INFINITY, -INFINITY, 1e30f, -3.4e38f};
    reset();
    pool = link_players(CROWD);
    for (int i = 0; i < CROWD; i++)
        players[i].actor.position0.y = hostile[i % 5];
    Test_Check(!Playerai_FindNearestPlayer(&pool, origin) &&
                   !Playerai_FindNearestLivePlayer(&pool, origin, nullptr),
               "positions that are not finite distances are never nearest");
    players[CROWD - 1].actor.position0.y = 1.0f;
    Test_Check(Playerai_FindNearestPlayer(&pool, origin) == &players[CROWD - 1] &&
                   Playerai_FindNearestLivePlayer(&pool, origin, nullptr) == &players[CROWD - 1],
               "one sane player among hostile ones is found");
    const CVector3 bad = {NAN, 0.0f, 0.0f};
    Test_Check(!Playerai_FindNearestPlayer(&pool, bad) &&
                   !Playerai_FindNearestLivePlayer(&pool, bad, nullptr),
               "a NaN point has no nearest");

    /* The plain search has a limit on the squared distance, the live search has none in practice.
     */
    reset();
    pool = link_players(2);
    const float edge = sqrtf(g_playerDamageTimerDurationScale);
    players[0].actor.position0.x = edge * 2.0f;
    players[1].actor.position0.x = 20000.0f;
    players[1].actor.position0.z = 10984.0f;
    Test_Check(!Playerai_FindNearestPlayer(&pool, origin), "the plain search stops at its limit");
    Test_Check(Playerai_FindNearestLivePlayer(&pool, origin, nullptr) == &players[0],
               "the live search reaches far");
    players[0].health = 0;
    Test_Check(Playerai_FindNearestLivePlayer(&pool, origin, nullptr) == &players[1],
               "the dead are skipped");
}

static void check_pool_walks(void) {
    static const int crowds[] = {0, 1, CROWD};
    for (size_t c = 0; c < 3; c++) {
        reset();
        CPlayerPool pool = link_players(crowds[c]);
        for (int i = 0; i < crowds[c]; i++) {
            players[i].ammo[5] = (i % 2 == 0) ? -1 : 0;
            players[i].computerControlled = i % 4 == 2;
        }
        int want = 0;
        for (int i = 0; i < crowds[c]; i++)
            want += i % 2 == 0 && i % 4 != 2;
        Test_Check(Playerai_CountLocalActivePlayers(&pool) == want, "local players are counted");
        Playerai_SetAllPlayerShields((char *)&pool, -5.0f);
        for (int i = 0; i < CROWD; i++)
            Test_Check(players[i].shield == (i < crowds[c] ? -5.0f : 0.0f),
                       "only listed players are written");
    }

    SharedPlayer *player = reset();
    static const s32 healths[] = {INT32_MIN, -1, 0, 25599, 25600, INT32_MAX};
    for (size_t i = 0; i < sizeof healths / sizeof healths[0]; i++) {
        player->health = healths[i];
        Test_Check(Playerai_IsHealthBelowThreshold(player, 0) == (healths[i] < 25600),
                   "the health threshold is a plain compare");
    }
    player->surfaced = 285;
    Test_Check(Playerai_GetSequenceFade(player) == 1.0f, "the fade starts full");
    player->surfaced = 1000;
    Test_Check(Playerai_GetSequenceFade(player) == 0.0f, "the fade ends at nothing");
    player->surfaced = 0;
    player->collisionState = 1;
    Test_Check(Playerai_GetSequenceFade(player) == 0.0f, "a contact ends the fade");
}

static void check_stun(void) {
    static const float large[] = {5.0f, 1e30f, 3e38f};
    SharedPlayer *player = reset();
    Playerai_ApplyStun(player, 0.0f);
    Playerai_ApplyStun(player, -0.0f);
    Playerai_ApplyStun(player, INFINITY);
    Playerai_ApplyStun(player, NAN);
    Test_Check(player->jumpCooldown == 0.0f && s_requests == 0, "no amount or a broken one, no stun");
    Playerai_ApplyStun(player, 1.0f);
    Test_Check(player->jumpCooldown == 15.0f && s_requests == 1 && s_action == 2 && s_states == 0,
               "one unit stuns for fifteen and lowers the weapon");
    for (size_t i = 0; i < sizeof large / sizeof large[0]; i++) {
        player = reset();
        Playerai_ApplyStun(player, large[i]);
        Test_Check(player->jumpCooldown == 75.0f, "a stun is capped");
        Playerai_ApplyStun(player, large[i]);
        Test_Check(player->jumpCooldown == 75.0f && s_requests == 1, "a full stun is not renewed");
    }

    player = reset();
    player->shield = 1e-45f;
    Playerai_ApplyStun(player, 1.0f);
    player->shield = 0.0f;
    player->fxFlags = 0x8000;
    Playerai_ApplyStun(player, 1.0f);
    player->fxFlags = 0;
    g_gameSettings.counters.enabled = 1;
    g_gameSettings.counters.m_nBastilleShield = 1;
    settings[0].character = 11;
    Playerai_ApplyStun(player, 1.0f);
    Test_Check(player->jumpCooldown == 0.0f && s_requests == 0, "each shield stops a stun");

    for (int alive = 0; alive < 2; alive++) {
        player = reset();
        player->marker = 1;
        player->markerState = 1;
        player->health = alive;
        player->actor.flags = 0x01000000;
        Playerai_ApplyStun(player, 1.0f);
        Test_Check(player->marker == 0 && player->markerState == 0 && player->actor.flags == 0,
                   "a stun drops the marker");
        Test_Check(s_states == alive && s_state == (alive ? 2 : 0), "only the living change state");
    }
}

static void check_climbing(void) {
    SharedPlayer *player = reset();
    s_motion = 0;
    player->pitch = 1.0f;
    player->turnAccumulator = 1.0f;
    Player_UpdateSwimmingState(player, &player->actor, g_frameElapsedTime);
    Test_Check(s_state == 5 && player->pitch == 0.0f && player->turnAccumulator == 0.0f &&
                   player->movementPosition.z != 0.0f,
               "leaving the surface pushes the player off it");
    player = reset();
    s_motion = 1;
    Player_UpdateSwimmingState(player, &player->actor, g_frameElapsedTime);
    Test_Check(s_state == 5 && player->movementPosition.z == 0.0f,
               "a moving surface does not push");

    static const float sticks[] = {-INFINITY, -1e30f, -1.0f, 1.0f, 1e30f, INFINITY};
    for (size_t i = 0; i < sizeof sticks / sizeof sticks[0]; i++) {
        player = reset();
        player->actor.motionState = 0x100;
        player->stick = sticks[i];
        Player_UpdateSwimmingState(player, &player->actor, g_frameElapsedTime);
        Test_Check(player->turnAccumulator >= g_playerClimbTurnMinimum &&
                       player->turnAccumulator <= g_playerClimbTurnMaximum,
                   "the turn stays inside its limits");
        Test_Check(s_states == 0, "the player stays on the surface");
    }

    static const float rates[] = {1.0f, 37.0f, 984.0f};
    for (size_t r = 0; r < 3; r++) {
        player = reset();
        player->actor.motionState = 0x100;
        g_frameElapsedTime = 30.0f / rates[r];
        player->movementTimeScale = 1.0f;
        player->liftInput = 1.0f;
        player->strafe = -1.0f;
        for (int step = 0; step < (int)rates[r] * 2; step++) {
            player->stateTime += g_frameElapsedTime;
            Player_UpdateSwimmingState(player, &player->actor, g_frameElapsedTime);
        }
        Test_Check(isfinite(player->movementPosition.x) && isfinite(player->movementPosition.y) &&
                       isfinite(player->movementPosition.z),
                   "two seconds of climbing stay finite at any tick rate");
        Test_Check(player->movementPosition.y > 0.0f && player->animationId != 0,
                   "lifting climbs and animates");
    }
}

static void check_wading(void) {
    static const float rates[] = {1.0f, 37.0f, 984.0f};
    for (size_t r = 0; r < 3; r++) {
        SharedPlayer *player = reset();
        player->actor.motionState = 0x2000;
        player->verticalSpeed = 6.0f;
        g_frameElapsedTime = 30.0f / rates[r];
        const int steps = (int)rates[r] * 3;
        for (int i = 0; i < steps; i++)
            Player_UpdateWadingState(player, &player->actor, g_frameElapsedTime);
        /* Three seconds are 90 frame units, and a step sounds after more than 11.25 of them. */
        const int most = (int)(90.0f / 11.25f);
        const int least = (int)(90.0f / (11.25f + g_frameElapsedTime)) - 1;
        Test_Check(s_sounds >= least && s_sounds <= most, "step sounds follow time, not ticks");
        Test_Check(s_states == 0 && player->actionState == 10, "a moving wader wades on");
    }

    SharedPlayer *player = reset();
    Player_UpdateWadingState(player, &player->actor, g_frameElapsedTime);
    Test_Check(s_state == 3 && s_states == 1 && player->actionState == 9, "dry ground ends wading");

    player = reset();
    player->actor.motionState = 0x2000;
    player->pitch = -1.5f;
    player->liftInput = 1.0f;
    Player_UpdateWadingState(player, &player->actor, g_frameElapsedTime);
    Test_Check(player->movementPosition.y < 0.0f, "looking down and lifting dives");

    static const float speeds[] = {-INFINITY, -1.024f, 0.0f, 1.024f, INFINITY, NAN};
    static const int animations[] = {2215, 2215, 20, 2210, 2210, 20};
    for (size_t i = 0; i < sizeof speeds / sizeof speeds[0]; i++) {
        player = reset();
        player->actor.motionState = 0x2000;
        player->movementSpeed = speeds[i];
        Player_UpdateWadingState(player, &player->actor, g_frameElapsedTime);
        Test_Check(player->animationId == animations[i], "speed picks the wading animation");
        player = reset();
        player->actor.motionState = 0x1000;
        player->movementSpeed = speeds[i];
        Player_UpdateFloatingState(player, &player->actor, g_frameElapsedTime);
        Test_Check(player->animationId == animations[i], "speed picks the floating animation");
    }
}

static void check_floating_exit(void) {
    static const struct {
        u32 motion;
        float time;
        int state;
    } cases[] = {{0, 2.0f, 0}, {0, 2.5f, 10}, {1, INFINITY, 2}, {0x1000, INFINITY, 0}, {0, NAN, 0}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        SharedPlayer *player = reset();
        player->actor.motionState = (s32)cases[i].motion;
        player->stateTime = cases[i].time;
        player->actor.position1.y = 4.0f;
        Player_UpdateFloatingState(player, &player->actor, g_frameElapsedTime);
        Test_Check(s_state == cases[i].state, "floating ends only out of water after two units");
        Test_Check((player->actor.position1.y == 0.0f) == (cases[i].state != 0),
                   "ending the float stops the fall");
    }
}

static void check_impact_slots(void) {
    static const struct {
        u16 type;
        s32 slot;
    } types[] = {{0, 3},   {1, 0},   {2, 0},   {3, 1},    {4, 1},    {5, 2},    {6, 2},    {7, 3},
                 {8, 3},   {9, 4},   {10, 4},  {11, 5},   {12, 5},   {13, 6},   {14, 6},   {15, 7},
                 {16, 7},  {17, 8},  {18, 8},  {19, 9},   {20, 9},   {21, 3},   {99, 3},   {100, 4},
                 {101, 3}, {102, 4}, {103, 9}, {1120, 4}, {1123, 4}, {1126, 4}, {65535, 3}};
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
        SharedPlayer *player = reset();
        player->actor.kind = 1;
        player->actor.type = types[i].type;
        Test_Check(Barrel_GetImpactSlot(player) == types[i].slot, "a type has its impact slot");
    }
    SharedPlayer *player = reset();
    player->actor.kind = 1;
    player->actor.type = 1120;
    player->actor.flags = 0x100000;
    player->fxFlags = 0x400;
    Test_Check(Barrel_GetImpactSlot(player) == 9, "a powered player takes the hard slot");
    player->fxFlags = 0;
    g_gameSettings.counters.enabled = 1;
    g_gameSettings.counters.m_nBastilleShield = 1;
    settings[0].character = 11;
    Test_Check(Barrel_GetImpactSlot(player) == 9, "so does a shielded character");
    g_gameSettings.counters.m_nBastilleShield = -1;
    Test_Check(Barrel_GetImpactSlot(player) == 4, "a spent shield does not");
}

static void check_weighted_animation(void) {
    static struct IntPair empty[] = {{-1, 41}};
    static struct IntPair masked[] = {{1, 10}, {2, 20}, {0, 30}, {4, 40}, {-1, 0}};
    static struct IntPair crowded[101];
    reset();
    Test_Check(Cbarrel_SelectWeightedAnimation(nullptr, 0, empty, -1) == 41,
               "an empty table gives its first id");
    Test_Check(Cbarrel_SelectWeightedAnimation(nullptr, 0, masked, 2) == 20,
               "the flags pick the only match");
    Test_Check(Cbarrel_SelectWeightedAnimation(nullptr, 0, masked, 0) == 10,
               "no match gives the first id");
    s_missing_below = 1000;
    Test_Check(Cbarrel_SelectWeightedAnimation(nullptr, 0, masked, -1) == 10,
               "missing animations give the first id");
    s_missing_below = 0;
    for (int i = 0; i < 100; i++) {
        crowded[i].first = 1;
        crowded[i].second = i;
    }
    crowded[100].first = -1;
    for (s_random = 0; s_random < 240; s_random++) {
        const s32 pick = Cbarrel_SelectWeightedAnimation(nullptr, 0, crowded, 1);
        Test_Check(pick >= 0 && pick < 24, "a crowded table keeps its first 24 choices");
    }
    s_random = 239;
    Test_Check(Cbarrel_SelectWeightedAnimation(nullptr, 0, crowded, 1) == 23,
               "the last kept choice can be drawn");
}

/**
 * Runs the AI and player stress checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    check_nearest();
    check_pool_walks();
    check_stun();
    check_climbing();
    check_wading();
    check_floating_exit();
    check_impact_slots();
    check_weighted_animation();
    puts("ai stress: ok");
    return 0;
}
