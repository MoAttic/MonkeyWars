/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Bot pickup goals, state choice, weapon choice, targeting and strafing over the real units, fed
 * with empty and full lists, out-of-range player, team and weapon values, boundary coordinates and
 * several call rates. */
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/WORLD.H"
#include "PORT/RUNNER_MATCH.H"
#include "test_check.h"
#include "match_roles.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <string.h>

enum { NODES = 8, LINKS = 16, TWO_WAY = 1, ONE_WAY = 2 };

/** The match stands at its first step, on which the even seats measure the ground. */
uint64_t Com_RngSharedStep(void) {
    return 0;
}

/** No scenario runs, so the bots drive no seat of a human. */
int Runner_BotPilot(void) {
    return 0;
}

CNavData g_navigationGraph;
Shared_World g_world;
GameSession g_gameSession;
Shared_Game g_gameSettings;
WeaponRecord *g_weaponInfoByType[22];
float g_portalEstimateEmptyDistance = -1.0f;
float g_portalExitEstimateEmptyDistance = -1.0f;
float g_portalSearchEmptyTotal = -1.0f;
float g_portalSearchInitialMinimum = -1.0f;
float g_portalFlaggedNodeCost = 51200.0f;
float g_portalResetSearchValue = -1.0f;
float g_portalRelatedGoalDefaultValue = -1.0f;
float g_teamMarkerAggressionScale = 0.6f;
float g_teamMarkerSeekBaseThreshold = 0.2f;
float g_teamMarkerSeekRandomRange = 1.0f;

void Portal_ResetSearchState(CNavData *);
void Route_ClearGoalList(void *);
s32 Nav_AddPickupGoalsByObjectIds(s32 *);
s32 Nav_SelectPickupGoal(AiController *);
s32 Nav_SelectCloseAttackPickupGoal(AiController *);
s32 Nav_SelectChaseObjectGoal(void *);
s32 Nav_SelectStationaryObjectGoal(AiController *);
s32 Nav_AddInactiveObjectGoals(void);
s32 Nav_IsPickupObjectInPairCategory(s32);
s32 Nav_IsPickupObjectInSixEntryCategory(s32);
s32 Nav_GetWeaponPickupGoalClass(void **);
void Nav_SetPickupGoalWeights(void *);
s32 Nav_SelectPlayerState(AiController *);
void Nav_RequestRandomArmedWeapon(void *);
void Nav_UpdatePursuitStrafe(SharedPlayer *);
s32 Target_UpdateTargetSelection(void *);
s32 Target_IsPreferredTargetAccepted(AiController *);
s32 Target_CountAcceptedTargets(AiController *);
s32 Target_FindNearestFlaggedTarget(AiController *);
s32 Nav_ShouldSeekUnclaimedTeamMarker(void **);
s32 Nav_EvaluateCaptureFlagMarkerSearch(void **);
int Weapon_HoldPinned(void *);
void Weapon_SupplyAmmoClasses(SharedPlayer *, s32);
void Nav_SelectAvailableWeapon(AiController *, s32 *);
int Nav_SelectWeaponFromFirstAmmoGroup(void *);
int Nav_SelectWeaponFromSecondAmmoGroup(void *);
int Nav_SelectWeaponFromThirdAmmoGroup(void *);
int Nav_SelectSecondAmmoGroupVariantOne(void *);
int Nav_SelectSecondAmmoGroupVariantTwo(void *);

/* ---- what the units call ---- */

static s32 randomScript[8];
static int randomCount, randomAt;
static u32 randomState;
s32 Graphu64_NextRandom(void) {
    if (randomAt < randomCount)
        return randomScript[randomAt++];
    randomState = randomState * 1103515245u + 12345u;
    return (s32)(randomState / 65536u % 32768u);
}
static void script_random(s32 a, s32 b, s32 c) {
    randomScript[0] = a, randomScript[1] = b, randomScript[2] = c;
    randomCount = 3, randomAt = 0;
}
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b) {
    *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z};
}
f32 Graphu64_GetSquaredDistance(void *left, void *right) {
    CVector3 d;
    Graphu64_SubtractVectors(&d, left, right);
    return d.x * d.x + d.y * d.y + d.z * d.z;
}
f32 Graphu64_GetPointDistance(void *left, void *right) {
    return sqrtf(Graphu64_GetSquaredDistance(left, right));
}

void Nav_SetLinkedActorNodeCosts(void *bot) {
    (void)bot;
}
void Nav_AccumulateNodeTickCosts(void) {}
void Nav_AddPickupCategoryCosts(void) {}

static int weaponClass, weaponAmmo, ammoCapacity, maxHealth, matchesFilter, stateEight;
static float aggression, randomBetween;
static s32 stateSet;
static SharedPlayer *carrier;
short Playerai_GetWeaponClassId(void *player, int weapon) {
    (void)player, (void)weapon;
    return (short)weaponClass;
}
short Playerai_GetWeaponAmmo(void *player, int weapon) {
    (void)player, (void)weapon;
    return (short)weaponAmmo;
}
int Player_GetAmmoCapacity(SharedPlayer *player, int ammoClass) {
    (void)player, (void)ammoClass;
    return ammoCapacity;
}
s32 Player_GetMaxHealth(void *player) {
    (void)player;
    return maxHealth;
}
s32 Scaled_SetBehaviourState(void *bot, s32 state) {
    (void)bot;
    stateSet = state;
    return 1;
}
s32 Scaled_MatchesBehaviorStateFilter(void *bot) {
    (void)bot;
    return matchesFilter;
}
s32 Scaled_IsBehaviorStateEight(void *bot) {
    (void)bot;
    return stateEight;
}
f32 Scaled_GetScaledAggression(void *bot) {
    (void)bot;
    return aggression;
}
void *Playerai_FindPlayerWithMarker(char *pool) {
    (void)pool;
    return carrier;
}
f32 Graphu64_RandomBetween(f32 low, f32 high) {
    (void)low, (void)high;
    return randomBetween;
}

static int pinnedWeapon = -1, hasAmmo = 1, effects, randomArmed[4], randomArmedAt;
/* No mode runs here, so the player chooses the weapon. */
int G_GameModeWeapon(const void *record);
int G_GameModeWeapon(const void *record) {
    (void)record;
    return -1;
}
int Runner_PinnedWeapon(const void *record) {
    (void)record;
    return pinnedWeapon;
}
void Random_NoteRunnerWeapon(const void *record, int selected, const char *name) {
    (void)record, (void)selected, (void)name;
}
s32 Playerai_PlayerHasAmmoForWeapon(SharedPlayer *player, s32 weapon) {
    (void)player;
    Test_Check(weapon >= 0 && weapon < 22, "only real weapons are asked about");
    return hasAmmo;
}
s32 Particle_CountOwnerListOneEffects(char *pool, SharedPlayer *player) {
    (void)pool, (void)player;
    return effects;
}
s32 Weapon_PickRandomArmedWeapon(void *player) {
    (void)player;
    return randomArmed[randomArmedAt++];
}

/* ---- the graph ---- */

static struct {
    s32 stride, count;
    NavigationPoint records[NODES];
} points;
static struct {
    s32 stride, count;
    NavigationPortal records[LINKS];
} links;
static NavigationSearchNode nodes[NODES];
static LevelActor objects[NODES];

static void build_line(int count, int kind) {
    memset(nodes, 0, sizeof nodes);
    memset(objects, 0, sizeof objects);
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    points.stride = (s32)sizeof points.records[0];
    points.count = count;
    links.stride = (s32)sizeof links.records[0];
    links.count = 0;
    for (int i = 0; i < count; ++i) {
        points.records[i] = (NavigationPoint){{100.0f * (float)i, 0.0f, 0.0f}, 0};
        nodes[i].key = i;
        nodes[i].next = i + 1 < count ? &nodes[i + 1] : nullptr;
        if (i)
            links.records[links.count++] = (NavigationPortal){(u16)(i - 1), (u16)i, (u8)kind};
    }
    g_navigationGraph.points = &points;
    g_navigationGraph.m_pusNavLinks = &links;
    g_navigationGraph.m_nNavNodes = count;
    g_navigationGraph.m_nNavLinks = links.count;
    g_navigationGraph.nodes = count ? nodes : nullptr;
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
}

static void put_object(int node, int id) {
    points.records[node].attributes = 0x10000u | (u32)id;
    nodes[node].object = &objects[node];
}

static AiController bot_at(s32 current) {
    AiController bot = {0};
    bot.current = current;
    bot.mode = current;
    for (int i = 0; i < 4; ++i)
        bot.queue[i] = -1;
    return bot;
}

/* ---- pickups ---- */

static void test_pickup_categories(void) {
    static const s32 ids[] = {INT_MIN, -1,   0,    1721, 1722, 1723,
                              1724,    3011, 3012, 3017, 3018, INT_MAX};
    for (size_t i = 0; i < sizeof ids / sizeof ids[0]; ++i) {
        Test_Check(Nav_IsPickupObjectInPairCategory(ids[i]) == (ids[i] == 1722 || ids[i] == 1723),
                   "pair range");
        Test_Check(Nav_IsPickupObjectInSixEntryCategory(ids[i]) ==
                       (ids[i] >= 3012 && ids[i] < 3018),
                   "six range");
    }
    static SharedPlayer player;
    void *handle = &player;
    static const int classes[][2] = {{0, 5},  {1, 6},        {2, 7},       {3, 4},
                                     {-1, 4}, {SHRT_MAX, 4}, {SHRT_MIN, 4}};
    for (size_t i = 0; i < sizeof classes / sizeof classes[0]; ++i) {
        weaponClass = classes[i][0];
        Test_Check(Nav_GetWeaponPickupGoalClass(&handle) == classes[i][1],
                   "weapon class to pickup goal");
    }
}

static void test_pickup_goals(void) {
    s32 ids[30] = {3031};
    AiController bot;

    build_line(0, TWO_WAY);
    Test_Check(Nav_AddPickupGoalsByObjectIds(ids) == 0 && Nav_AddInactiveObjectGoals() == 0,
               "an empty graph");
    static const s32 states[] = {INT_MIN, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, INT_MAX};
    for (size_t i = 0; i < sizeof states / sizeof states[0]; ++i) {
        bot = bot_at(0);
        bot.routeState = states[i];
        Test_Check(Nav_SelectPickupGoal(&bot) == 1 && bot.routeState == -1 && !bot.routeObject,
                   "has no pickup");
    }
    bot = bot_at(0);
    Test_Check(Nav_SelectCloseAttackPickupGoal(&bot) == 1 && bot.routeState == -1,
               "no close attack pickup");
    bot.routeState = 0;
    Test_Check(Nav_SelectStationaryObjectGoal(&bot) == 1 && bot.routeState == -1,
               "no stationary object");
    bot.routeState = 0;
    Test_Check(Nav_SelectChaseObjectGoal(&bot) == 1 && bot.routeState == -1, "no chase object");

    build_line(6, TWO_WAY);
    put_object(2, 3031);
    put_object(4, 3031);
    Test_Check(Nav_AddPickupGoalsByObjectIds(ids) == 2,
               "inactive pickups still count when none is active");
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
    objects[4].behavior.actionTimer = 1;
    Test_Check(Nav_AddPickupGoalsByObjectIds(ids) == 1 && nodes[4].goal && !nodes[2].goal,
               "active ones win");

    bot = bot_at(0);
    Test_Check(Nav_SelectCloseAttackPickupGoal(&bot) == 1 && bot.mode == 4 &&
                   bot.routeObject == &objects[4],
               "the close attack goal is the active pickup");
    Test_Check(bot.queue[0] == 1 && bot.queue[3] == 4, "with a route to it");
    bot = bot_at(4);
    Test_Check(Nav_SelectCloseAttackPickupGoal(&bot) == 1 && bot.mode == 4 && bot.queue[0] == 4,
               "standing on the goal");

    /* A route object already chosen is left alone, whatever the state. */
    bot = bot_at(0);
    bot.routeObject = &objects[1];
    bot.routeState = INT_MAX;
    Test_Check(Nav_SelectPickupGoal(&bot) == 1 && bot.routeObject == &objects[1],
               "a chosen pickup stays");

    build_line(6, ONE_WAY);
    put_object(1, 1722);
    bot = bot_at(5);
    bot.routeState = 2;
    Test_Check(Nav_SelectPickupGoal(&bot) == 1 && bot.routeState == -1 && !bot.routeObject &&
                   bot.mode == 5,
               "an unreachable pickup is dropped");
    bot = bot_at(0);
    bot.routeState = 2;
    Test_Check(Nav_SelectPickupGoal(&bot) == 1 && bot.mode == 1 && bot.routeObject == &objects[1],
               "a reachable one");

    build_line(4, TWO_WAY);
    put_object(1, 1614);
    put_object(3, 1614);
    objects[1].behavior.state = 1;
    Test_Check(Nav_AddInactiveObjectGoals() == 1 && nodes[3].goal && !nodes[1].goal,
               "only objects in state 0");
    bot = bot_at(0);
    Test_Check(Nav_SelectStationaryObjectGoal(&bot) == 1 && bot.mode == 3,
               "the stationary object is the goal");

    build_line(4, TWO_WAY);
    put_object(2, 1619);
    bot = bot_at(0);
    Test_Check(Nav_SelectChaseObjectGoal(&bot) == 1 && bot.mode == 2 && bot.queue[1] == 2,
               "the chase object");
}

static void test_goal_weights(void) {
    static Shared_Particle particles[3];
    static LevelActor owner;
    static SharedPlayer self;
    void *bot = &self;
    struct EffectSystem *system = (struct EffectSystem *)&g_world.batchSlotPool;

    build_line(4, TWO_WAY);
    Nav_SetPickupGoalWeights((void *)&bot);
    for (int i = 0; i < 4; ++i)
        Test_Check(nodes[i].extra == 0.0f, "no effects, no weight");

    memset(particles, 0, sizeof particles);
    memset(&owner, 0, sizeof owner);
    particles[0].inst.type = 1026;
    particles[0].inst.pos = (CVector3){-FLT_MAX, FLT_MAX, FLT_MAX};
    particles[1].inst.type = 1054;
    particles[1].inst.pos = (CVector3){210.0f, 0.0f, 0.0f};
    particles[2].inst.type = UINT16_MAX;
    particles[0].next = &particles[1];
    particles[1].next = &particles[2];
    system->lists[2].head = &particles[0];
    Nav_SetPickupGoalWeights((void *)&bot);
    Test_Check(nodes[0].extra == 51200.0f && nodes[2].extra == 0.0f,
               "an unowned mine weighs nothing");

    particles[1].owner = &owner;
    owner.kind = 1;
    owner.flags = 0x100000;
    Nav_SetPickupGoalWeights((void *)&bot);
    Test_Check(nodes[2].extra == 51200.0f && nodes[1].extra == 0.0f && nodes[3].extra == 0.0f,
               "another player's effect makes the nearest node dear");
    system->lists[2].head = nullptr;
}

/* ---- state choice and team marker ---- */

static SharedPlayer me;
static Shared_PlayerSettingsRecord *const myRecord = g_gameSettings.playerSettings;

static AiController healthy_bot(void) {
    AiController bot = {0};
    memset(&me, 0, sizeof me);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    G_RolesEnd();
    me.record = myRecord;
    me.health = 25600;
    me.aiController = nullptr;
    bot.player = &me;
    maxHealth = 25600;
    weaponAmmo = 50;
    ammoCapacity = 100;
    aggression = 0.5f;
    matchesFilter = stateEight = 0;
    carrier = nullptr;
    stateSet = -1;
    randomBetween = 0.0f;
    return bot;
}

static void test_player_state(void) {
    AiController bot = healthy_bot();
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == -1,
               "a healthy bot without a target keeps its state");

    bot = healthy_bot();
    me.health = INT_MIN;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 8 && bot.routeState == 1,
               "negative health heals");

    bot = healthy_bot();
    maxHealth = 0;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == -1,
               "a zero maximum does not call for health");
    bot = healthy_bot();
    maxHealth = 0;
    me.health = 0;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == -1, "nor does zero over zero");

    bot = healthy_bot();
    weaponAmmo = 0;
    weaponClass = 2;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 8 && bot.routeState == 7,
               "an empty weapon reloads");
    bot = healthy_bot();
    ammoCapacity = 0;
    weaponAmmo = 0;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == -1,
               "a weapon without capacity counts as full");
    bot = healthy_bot();
    weaponAmmo = -1;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == -1,
               "so does one without ammunition use");

    bot = healthy_bot();
    bot.state = 13;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 8 && bot.routeState == 4,
               "an empty pack restocks");

    bot = healthy_bot();
    matchesFilter = 1;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 2, "no target: roam");
    bot = healthy_bot();
    bot.target = &me;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 1, "a target: attack");
    myRecord->controlMode = 1;
    myRecord->character = 12;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 13,
               "character 12 attacks its own way");
    bot = healthy_bot();
    stateEight = 1;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 2,
               "a supplied bot leaves the pickup run");

    bot = healthy_bot();
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    carrier = &me;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 10, "the carrier runs home");
    static SharedPlayer other;
    carrier = &other;
    bot.target = &other;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 1,
               "another carrier with a target: attack");

    bot = healthy_bot();
    Test_Roles(ROLES_FRAG_TAG);
    G_MonkeyMark(myRecord);
    g_gameSettings.counters.m_FragTagFlipTimer = INT_MAX;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 2 && bot.behaviorStateWordA == 1,
               "tagged: flee");
    bot.state = 2;
    stateSet = -1;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == -1, "already fleeing");
    g_gameSettings.counters.m_FragTagFlipTimer = INT_MIN;
    Test_Check(Nav_SelectPlayerState(&bot) == 1 && stateSet == 11, "the flip is over");
}

static void test_team_marker(void) {
    AiController bot = healthy_bot();
    void **handle = (void **)&bot;
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(handle) == 0, "no flag game, no marker");
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    randomBetween = 1.0f;
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(handle) == 1, "a high roll seeks");
    Test_Check(Nav_EvaluateCaptureFlagMarkerSearch(handle) == 1, "the handler finishes");
    aggression = NAN;
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(handle) == 0, "a NaN aggression does not seek");
    aggression = 0.0f;
    randomBetween = 0.0f;
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(handle) == 0, "a low roll does not");
    randomBetween = 1.0f;
    carrier = &me;
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(handle) == 0, "a claimed marker is not sought");
    carrier = nullptr;
    Test_Check(G_FlagClaim(myRecord), "the bot takes the flag");
    Test_Check(Nav_ShouldSeekUnclaimedTeamMarker(handle) == 0, "nor by its carrier");
}

/* ---- targeting ---- */

static SharedPlayer foes[10];
static Shared_PlayerSettingsRecord foeRecords[10];

static AiController hunter(int candidates) {
    AiController bot = healthy_bot();
    memset(foes, 0, sizeof foes);
    memset(foeRecords, 0, sizeof foeRecords);
    bot.candidateCount = candidates;
    for (int i = 0; i < candidates; ++i) {
        foes[i].actor.behavior.animation = &foes[i];
        foes[i].actor.flags = 0x100000;
        foes[i].actor.position0 = (CVector3){100.0f * (float)(10 - i), 1.0f, -1.0f};
        foes[i].record = &foeRecords[i];
        foes[i].health = 1;
        bot.candidates[i] = &foes[i].actor;
        bot.candidateAccepted[i] = 1;
        bot.candidateDistances[i] = 100 * (10 - i);
    }
    return bot;
}

void *Scaled_GetControllerPosition(AiController *bot) {
    return &((SharedPlayer *)bot->player)->actor.position0;
}

static void test_target_lists(void) {
    AiController bot = hunter(0);
    Test_Check(Target_CountAcceptedTargets(&bot) == 0 &&
                   Target_FindNearestFlaggedTarget(&bot) == -1,
               "empty list");
    bot.candidateCount = INT_MIN;
    Test_Check(Target_FindNearestFlaggedTarget(&bot) == -1, "a negative count is empty");
    Test_Check(Target_IsPreferredTargetAccepted(&bot) == 0, "no preferred target");
    bot.candidateCount = 0;
    Test_Check(Target_UpdateTargetSelection(&bot) == 1 && !bot.target, "nothing to target");

    bot = hunter(10);
    Test_Check(Target_CountAcceptedTargets(&bot) == 10 &&
                   Target_FindNearestFlaggedTarget(&bot) == 9,
               "full list");
    bot.candidateDistances[9] = 0;
    bot.candidateDistances[8] = 0;
    Test_Check(Target_FindNearestFlaggedTarget(&bot) == 8, "a tie keeps the first");
    for (int i = 0; i < 10; ++i)
        bot.candidateDistances[i] = INT_MAX;
    Test_Check(Target_FindNearestFlaggedTarget(&bot) == 0,
               "the farthest possible distance still counts");
    for (int i = 0; i < 10; ++i)
        bot.candidateAccepted[i] = 0;
    Test_Check(Target_FindNearestFlaggedTarget(&bot) == -1 &&
                   Target_CountAcceptedTargets(&bot) == 0,
               "none taken");
    bot.preferred = &foes[9].actor;
    Test_Check(Target_IsPreferredTargetAccepted(&bot) == 0, "a rejected preferred target");
    bot.candidateAccepted[9] = INT_MIN;
    Test_Check(Target_IsPreferredTargetAccepted(&bot) == 1, "any non zero mark accepts it");
}

static bool same_bits(const CVector3 *a, const CVector3 *b) {
    u32 left[3], right[3];
    memcpy(left, a, sizeof left);
    memcpy(right, b, sizeof right);
    return left[0] == right[0] && left[1] == right[1] && left[2] == right[2];
}

static void test_target_selection(void) {
    AiController bot = hunter(3);
    Test_Check(Target_UpdateTargetSelection(&bot) == 1 && bot.target == &foes[2].actor,
               "the nearest is taken");
    Test_Check(bot.targetPosition.x == 800.0f && bot.targetPosition.z == -1.0f,
               "with its position");

    bot = hunter(3);
    bot.preferred = &foes[0].actor;
    Test_Check(Target_UpdateTargetSelection(&bot) == 1 && bot.target == &foes[0].actor,
               "the preferred one first");

    for (int drop = 0; drop < 3; ++drop) {
        bot = hunter(2);
        bot.target = &foes[0].actor;
        bot.candidateCount = 0;
        matchesFilter = 1;
        if (drop == 0)
            foes[0].health = 0;
        if (drop == 1)
            foes[0].fxFlags = 0x20;
        if (drop == 2) {
            g_gameSettings.counters.teams = INT_MIN;
            myRecord->rank = foeRecords[0].rank = 3;
        }
        Test_Check(Target_UpdateTargetSelection(&bot) == 1 && !bot.target,
                   "dead, stunned or friendly is dropped");
    }

    bot = hunter(1);
    bot.target = &foes[0].actor;
    bot.candidateAccepted[0] = 0;
    matchesFilter = 1;
    bot.state = 1;
    foes[0].actor.position0.x = 4000.0f;
    Test_Check(Target_UpdateTargetSelection(&bot) == 1 && !bot.target,
               "a far target is let go in state 1");

    static const float edges[] = {0.0f, -0.0f, FLT_MAX, -FLT_MAX, INFINITY, -INFINITY, NAN};
    for (size_t i = 0; i < sizeof edges / sizeof edges[0]; ++i) {
        bot = hunter(1);
        bot.target = &foes[0].actor;
        matchesFilter = 1;
        foes[0].actor.position0 = (CVector3){edges[i], edges[i], edges[i]};
        Test_Check(Target_UpdateTargetSelection(&bot) == 1 && bot.target == &foes[0].actor,
                   "boundary position");
        Test_Check(same_bits(&bot.targetPosition, &foes[0].actor.position0), "is copied");
    }
}

/* ---- weapons ---- */

static WeaponSelectionDefinition definition;
static s16 ammoClass[22][4];
static WeaponRecord weapons[22];
static s32 ammo[8];

static AiController armed_bot(void) {
    AiController bot = healthy_bot();
    static struct Model model;
    memset(&model, 0, sizeof model);
    for (int i = 0; i < 22; ++i) {
        memset(&weapons[i], 0, sizeof weapons[i]);
        ammoClass[i][0] = 0;
        ammoClass[i][1] = 10;
        ammoClass[i][3] = 1;
        weapons[i].classes.weaponClass = ammoClass[i];
        g_weaponInfoByType[i] = &weapons[i];
    }
    for (int i = 0; i < 8; ++i) {
        model.slots[i] = 1219 + i;
        ammo[i] = 1;
    }
    me.actor.definition = &model;
    me.computerControlled = 1;
    me.selectedWeapon = -1;
    me.requestedWeapon = -1;
    bot.actionDelay = 9;
    pinnedWeapon = -1;
    hasAmmo = 1;
    effects = 0;
    randomCount = randomAt = 0;
    return bot;
}

static void test_weapon_choice(void) {
    AiController bot = armed_bot();
    me.computerControlled = 0;
    Nav_SelectAvailableWeapon(&bot, ammo);
    Test_Check(me.requestedWeapon == -1, "a human keeps the choice");

    bot = armed_bot();
    memset(ammo, 0, sizeof ammo);
    Nav_SelectAvailableWeapon(&bot, ammo);
    Test_Check(me.requestedWeapon == -1 && bot.actionDelay == 9, "no ammunition, no choice");
    bot = armed_bot();
    hasAmmo = 0;
    Nav_SelectAvailableWeapon(&bot, ammo);
    Test_Check(me.requestedWeapon == -1, "no weapon can fire");

    bot = armed_bot();
    for (int i = 0; i < 8; ++i)
        ((struct Model *)me.actor.definition)->slots[i] = i % 2 ? 0 : 1218;
    Nav_SelectAvailableWeapon(&bot, ammo);
    Test_Check(me.requestedWeapon == -1, "slots below the first weapon are empty");

    static const int modes[] = {0, 1, 2, 3, 255};
    for (size_t m = 0; m < sizeof modes / sizeof modes[0]; ++m) {
        for (int roll = 0; roll < 16; ++roll) {
            bot = armed_bot();
            for (int i = 2; i < 8; ++i)
                ammoClass[i][0] = (s16)(i % 3);
            myRecord->team = (u8)modes[m];
            script_random(roll, roll, roll);
            Nav_SelectAvailableWeapon(&bot, ammo);
            int pick = me.requestedWeapon;
            Test_Check(pick >= 0 && pick < 8 && bot.actionDelay == 0, "a held weapon is picked");
            if (modes[m] == 1)
                Test_Check(pick < 2 || pick % 3 != 2, "mode 1 skips class 2");
            if (modes[m] == 0 || modes[m] > 2) {
                Test_Check(pick < 2 || pick % 3 == 0 || (pick == 5),
                           "mode 0 skips classes 1 and 2");
                Test_Check(myRecord->team == 0, "an unknown mode is reset");
            }
        }
    }

    bot = armed_bot();
    me.selectedWeapon = 3;
    script_random(99, 0, 0);
    Nav_SelectAvailableWeapon(&bot, ammo);
    Test_Check(me.requestedWeapon == -1, "a held weapon is mostly kept");
    script_random(20, 5, 0);
    Nav_SelectAvailableWeapon(&bot, ammo);
    Test_Check(me.requestedWeapon >= 0, "and sometimes swapped");
    me.requestedWeapon = -1;
    effects = 1;
    script_random(0, 0, 0);
    Nav_SelectAvailableWeapon(&bot, ammo);
    Test_Check(me.requestedWeapon == -1, "not while its effects live");
    effects = 0;
    me.selectedWeapon = 4;
    me.weapon.behavior.fireMode = 2;
    myRecord->team = 2;
    Nav_SelectAvailableWeapon(&bot, ammo);
    Test_Check(me.requestedWeapon == -1, "nor while weapon 4 fires its second mode");

    int (*const groups[])(void *) = {
        Nav_SelectWeaponFromFirstAmmoGroup, Nav_SelectWeaponFromSecondAmmoGroup,
        Nav_SelectWeaponFromThirdAmmoGroup, Nav_SelectSecondAmmoGroupVariantOne,
        Nav_SelectSecondAmmoGroupVariantTwo};
    static const int group[] = {0, 1, 2, 1, 1};
    for (size_t g = 0; g < 5; ++g) {
        bot = armed_bot();
        memset(&definition, 0, sizeof definition);
        definition.ammoGroups[group[g]][7] = -1;
        /* The model the weapon slots come from and the ammunition groups are one definition record.
         */
        for (int i = 0; i < 8; ++i)
            memcpy(definition.reserved0 + 0x4C + 4 * (size_t)i, &(s32){1219 + i}, sizeof(s32));
        me.actor.definition = &definition;
        Test_Check(groups[g](&bot) == 1 && me.requestedWeapon == 7,
                   "each handler reads its ammunition group");
    }
}

static void test_supply_and_pin(void) {
    (void)armed_bot();
    static const s16 slots[] = {SHRT_MIN, -1, AMMO_CLASS_COUNT, SHRT_MAX};
    for (size_t i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        ammoClass[0][0] = slots[i];
        Weapon_SupplyAmmoClasses(&me, 0);
        for (int a = 0; a < AMMO_CLASS_COUNT; ++a)
            Test_Check(me.ammo[a] == 0, "a slot out of range is left alone");
    }
    ammoClass[0][0] = AMMO_CLASS_COUNT - 1;
    ammoClass[0][1] = -5;
    ammoClass[0][3] = 3;
    Weapon_SupplyAmmoClasses(&me, 0);
    Test_Check(me.ammo[AMMO_CLASS_COUNT - 1] == 3, "the last slot holds at least one use");

    static const int bad[] = {INT_MIN, -1, 22, INT_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        pinnedWeapon = bad[i];
        Test_Check(Weapon_HoldPinned(&me) == 0, "an unknown pinned weapon is ignored");
    }
}

static void test_random_armed(void) {
    AiController bot = armed_bot();
    script_random(21, 0, 0);
    Nav_RequestRandomArmedWeapon(&bot);
    Test_Check(me.requestedWeapon == -1 && bot.actionDelay == 9, "a roll of 21 keeps the weapon");

    bot = armed_bot();
    script_random(120, 0, 0);
    randomArmed[0] = INT_MAX;
    randomArmed[1] = 16;
    randomArmed[2] = 15;
    randomArmedAt = 0;
    Nav_RequestRandomArmedWeapon(&bot);
    Test_Check(me.requestedWeapon == 15 && bot.actionDelay == 0 && randomArmedAt == 3,
               "weapons from 16 are redrawn");
}

/* ---- strafing ---- */

static SharedPlayer prey;
static AiController preyBot;
static int sightChecks, sector, steered;

void Nav_RunBehaviorHandler(AiController *bot) {
    (void)bot;
}
s32 Nav_CanSeeTarget(const AiController *bot, const SharedPlayer *target) {
    (void)bot, (void)target;
    ++sightChecks;
    return 1;
}
f32 Scaled_ScaleCharacterSettingByDifficulty(AiController *bot) {
    (void)bot;
    return 10.0f;
}
f32 Scaled_UpdateDifficultyAimJitter(AiController *bot) {
    (void)bot;
    return 0.0f;
}
f32 Nav_SteerTowardPoint(AiController *bot, CVector3 *point, f32 a, f32 b) {
    (void)bot, (void)point, (void)a, (void)b;
    ++steered;
    return 0.0f;
}
s32 Wheel_GetDirectionSector(f32 angle) {
    (void)angle;
    return sector;
}
void Wheel_MeasureWheelClearance(SharedPlayer *player, s32 direction) {
    (void)player, (void)direction;
}
void Portal_DispatchActorBehavior(AiController *bot) {
    (void)bot;
}
void Nav_SteerAlongRoute(AiController *bot) {
    (void)bot;
}
void Nav_UpdatePlayerSteering(AiController *bot) {
    (void)bot;
}

static AiController stalker;

static void start_strafe(float range) {
    static struct {
        s32 stride, reserved;
        u8 entries[16];
    } relation = {1, 0, {0}};
    stalker = healthy_bot();
    memset(&prey, 0, sizeof prey);
    memset(&preyBot, 0, sizeof preyBot);
    memset(relation.entries, 1, sizeof relation.entries);
    build_line(4, TWO_WAY);
    g_navigationGraph.links = &relation;
    me.actor.behavior.animation = &me;
    me.aiController = &stalker;
    prey.actor.behavior.animation = &prey;
    prey.aiController = &preyBot;
    prey.actor.position0.x = range;
    stalker.target = &prey;
    for (int i = 0; i < 8; ++i)
        stalker.clearance[i] = 1000.0f;
    sightChecks = steered = sector = 0;
    randomCount = randomAt = 0;
}

static void test_strafe_rates(void) {
    static const int rates[] = {1, 37, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        start_strafe(5000.0f);
        int calls = rates[r] * 10, rerolls = 0, last = 0;
        for (int i = 1; i <= calls; ++i) {
            int before = stalker.timer;
            Nav_UpdatePursuitStrafe(&me);
            if (before <= 1) {
                Test_Check(last == 0 || (i - last >= 12 && i - last <= 15),
                           "rerolls are 12 to 15 calls apart");
                last = i;
                ++rerolls;
            }
            Test_Check(stalker.pattern >= 0 && stalker.pattern <= 2, "a known pattern");
            Test_Check(me.strafe == 0.0f || me.strafe == 4.0f || me.strafe == -4.0f,
                       "at the scaled speed");
        }
        Test_Check(sightChecks == (calls + 3) / 4, "sight is checked every fourth call");
        Test_Check(steered == calls && stalker.frames == calls, "every call steers");
        Test_Check(rerolls >= calls / 15 && rerolls <= calls / 12 + 1,
                   "the rerolls follow the calls");
    }
}

static void test_strafe_edges(void) {
    start_strafe(5000.0f);
    stalker.target = nullptr;
    Nav_UpdatePursuitStrafe(&me);
    Test_Check(sightChecks == 0 && steered == 0, "no target, no strafe");

    start_strafe(599.0f);
    Nav_UpdatePursuitStrafe(&me);
    Test_Check(stateSet == 7 && stalker.combat == 3, "too close backs off");
    start_strafe(600.0f);
    Nav_UpdatePursuitStrafe(&me);
    Test_Check(stateSet == -1 && steered == 1, "exactly 600 still strafes");

    start_strafe(5000.0f);
    me.actor.motionState = 0x1000;
    Nav_UpdatePursuitStrafe(&me);
    Test_Check(stateSet == 12, "a swimmer chasing a walker changes state");

    for (int pattern = 0; pattern < 2; ++pattern) {
        start_strafe(NAN);
        stalker.timer = INT_MAX;
        stalker.pattern = pattern;
        sector = 7;
        stalker.clearance[7] = 99.0f;
        me.strafe = 1.0f;
        me.playerIndex = INT_MIN;
        Nav_UpdatePursuitStrafe(&me);
        Test_Check(me.strafe == 0.0f && stalker.pattern == 2, "a wall stops the strafe");
    }

    start_strafe(5000.0f);
    g_navigationGraph.links = &(struct {
        s32 stride, reserved;
        u8 entries[16];
    }){1, 0, {0}};
    preyBot.current = 3;
    Nav_UpdatePursuitStrafe(&me);
    Test_Check(stalker.fallback == 3 && stateSet == 1,
               "a target that moves out of sight restarts the attack");
}

int main(void) {
    test_pickup_categories();
    test_pickup_goals();
    test_goal_weights();
    test_player_state();
    test_team_marker();
    test_target_lists();
    test_target_selection();
    test_weapon_choice();
    test_supply_and_pin();
    test_random_armed();
    test_strafe_rates();
    test_strafe_edges();
    puts("nav pickup, strafe and target edges: pass");
    return 0;
}
