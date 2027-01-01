/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bots of a crowded match keep apart, and those of a match of four play as they always did. The real target choice, roaming,
 * route search, steering and crowd rules run over a small level. The match moves sixteen bodies that block and hurt each other
 * in an arena with a wall and two doors, once with the crowd rules asleep and once with them, and compares how far the fighters
 * spread. A bot keeps the distances COMBAT.c rolls for a ranged and for a close fight. */
#include "AI/NAV/BEHAVIOR_STATE.H"
#include "AI/NAV/CROWD.H"
#include "AI/NAV/STALL.H"
#include "ANIM/RAY180.H"
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/WORLD.H"
#include "level/level_nav.h"
#include "server/sv_bot_spread.h"
#include "test_check.h"

#include <math.h>
#include <string.h>

enum { FIGHTERS = 16, WIDE = 8, DEEP = 6, NODES = WIDE * DEEP, LINKS = 2 * NODES, WALK = 1, GROUND = 4, CLIMBING = 0x2000,
    OF_PLAYER = 0x300000, ORIGINAL = 4, WALL = WIDE / 2, SECTORS = 8, HEALTH = 256 * 60 };

static const f32 GAP = 400.0f;     /* from one node to the next */
static const f32 PI = 3.1415927f;
static const f32 FAR_SIDE = 307.2f; /* as far as a bot looks for a wall */

extern void Nav_ChooseNewRoamingGoal(void *controller);
extern void Nav_SteerAlongRoute(AiController *controller);
extern void Nav_UpdatePlayerSteering(AiController *controller);
extern s32 Nav_RebuildRequestedGoalRoute(void *controller);
extern s32 Target_UpdateTargetSelection(void *controller);
extern void Portal_ResetSearchState(CNavData *graph);
extern void Route_ClearGoalList(void *graph);
extern void Scaled_ClearNodeQueue(AiController *controller);

CNavData g_navigationGraph;
Shared_World g_world;
Shared_Game g_gameSettings;
GameSession g_gameSession;
CVector3 g_actorRadialDirections[SECTORS] = {{0, 0, 1}, {0.7071f, 0, 0.7071f}, {1, 0, 0}, {0.7071f, 0, -0.7071f},
    {0, 0, -1}, {-0.7071f, 0, -0.7071f}, {-1, 0, 0}, {-0.7071f, 0, 0.7071f}};

static struct { s32 stride, count; NavigationPoint records[NODES]; } points;
static struct { s32 stride, count; NavigationPortal records[LINKS]; } links;
static NavigationSearchNode nodes[NODES];
static AiController brains[FIGHTERS];
static SharedPlayer players[FIGHTERS];
static Shared_PlayerSettingsRecord records[FIGHTERS];
static f32 clear_ground;
static f32 clear_way[SECTORS]; /* how far a body can go to each side, for a bot that no match moves */
static bool hidden;            /* a wall stands between any two fighters */
static bool in_match;          /* the arena answers for walls instead */
static u32 random_state;
static int draws;
static u64 step;

/* What the units call outside the routes. */
void Nav_SetLinkedActorNodeCosts(void *controller) { (void)controller; }
void Nav_AccumulateNodeTickCosts(void) {}
void Nav_AddPickupCategoryCosts(void) {}
struct CCollisionInfo2_t g_portalAlternateCollisionQuery, g_portalModeCollisionQuery, g_portalNoModelFlagCollisionQuery,
    g_portalDefaultCollisionQuery;
f32 g_frameElapsedTime = 0.5f, g_portalNodeWaitAndHeightOffset[2] = {15.0f, 61.4399986f};
s32 Insthdr_GetModelCollisionFlag1(void *body) { (void)body; return 0; }
s32 Insthdr_IsInactiveOrCollisionOption4(void *body) { (void)body; return 0; }
s32 Insthdr_GetModelCollisionFlag8(void *body) { (void)body; return 0; }
s32 Unicol_MoveActorWithCollision(LevelActor *body, CVector3 to, u32 *query, f32 time)
{
    (void)body, (void)to, (void)query, (void)time;
    return 0;
}
void *InstHdr_GetEnabledItemValue(SharedPlayer *body) { (void)body; return 0; }
f32 Gobjinst_GetActorRadius(LevelActor *body) { (void)body; return 40.0f; }
f32 Graphu64_ArcCos(f32 value) { return acosf(value); }
void Graphu64_SubtractVectors(CVector3 *out, CVector3 *a, CVector3 *b)
{
    *out = (CVector3){a->x - b->x, a->y - b->y, a->z - b->z};
}
f32 Graphu64_GetPointDistance(void *left, void *right)
{
    CVector3 d;
    Graphu64_SubtractVectors(&d, left, right);
    return sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
}
s32 Graphu64_NextRandom(void)
{
    ++draws;
    random_state = random_state * 1103515245u + 12345u;
    return (s32)(random_state >> 16u & 0x7FFFu);
}
u64 Com_RngSharedStep(void) { return step; }
void Nav_SelectFlaggedRoamingGoal(void *controller) { (void)controller; }
void Wheel_MeasureWheelClearance(SharedPlayer *body, s32 wheel) { body->aiController->clearance[wheel] = clear_ground; }
const Level *Level_InPlay(void) { return 0; }
const MoTechNavMesh *Level_Nav(const Level *level) { (void)level; return 0; }
bool LevelNav_Toward(const MoTechNavMesh *nav, const float from[3], const float to[3], float out[3])
{
    (void)nav, (void)from, (void)to, (void)out;
    return false;
}

static bool is_walled(const CVector3 *from, const CVector3 *to);
static bool is_inside(const CVector3 *at);
s32 Nav_CanSeePlayer(SharedPlayer *viewer, const SharedPlayer *other)
{
    if (in_match) return !is_walled(&viewer->actor.position0, &other->actor.position0);
    return !hidden;
}
void Wheel_MeasureWheelReach(SharedPlayer *body, s32 wheel)
{
    const CVector3 *from = &body->actor.position0, *side = &g_actorRadialDirections[wheel];
    f32 *reach = &((AiController *)body->aiController)->reach[wheel];
    *reach = clear_way[wheel];
    for (int stride = 0; in_match && (f32)stride * 16.0f < FAR_SIDE; ++stride) {
        const f32 way = (f32)stride * 16.0f;
        const CVector3 to = {from->x + side->x * way, 0.0f, from->z + side->z * way};
        if (is_inside(&to) && !is_walled(from, &to)) continue;
        *reach = way;
        return;
    }
}

static CVector3 place_of(int node)
{
    const int column = node % WIDE, row = node / WIDE;
    return (CVector3){GAP * (f32)column, 0.0f, GAP * (f32)row};
}

/** Tells whether a row of nodes leads through the wall in the middle. */
static bool is_door(int row)
{
    return row == 1 || row == DEEP - 2;
}

/** Lays a grid of nodes and puts each fighter on a node of its own. The match counts as many fighters as it is told. */
static void reset(int counted)
{
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    memset(&g_gameSession, 0, sizeof g_gameSession);
    memset(nodes, 0, sizeof nodes);
    memset(brains, 0, sizeof brains);
    memset(players, 0, sizeof players);
    points.stride = (s32)sizeof points.records[0];
    links.stride = (s32)sizeof links.records[0];
    points.count = NODES;
    links.count = 0;
    for (int i = 0; i < NODES; ++i) {
        points.records[i] = (NavigationPoint){place_of(i), 0};
        nodes[i].key = i;
        nodes[i].next = i + 1 < NODES ? &nodes[i + 1] : 0;
        if (i % WIDE + 1 < WIDE && (i % WIDE + 1 != WALL || is_door(i / WIDE))) links.records[links.count++] = (NavigationPortal){(u16)i, (u16)(i + 1), WALK};
        if (i + WIDE < NODES) links.records[links.count++] = (NavigationPortal){(u16)i, (u16)(i + WIDE), WALK};
    }
    g_navigationGraph.points = &points;
    g_navigationGraph.m_nNavNodes = NODES;
    g_navigationGraph.m_pusNavLinks = &links;
    g_navigationGraph.m_nNavLinks = links.count;
    g_navigationGraph.nodes = nodes;
    Portal_ResetSearchState(&g_navigationGraph);
    Route_ClearGoalList(&g_navigationGraph);
    for (int i = 0; i < FIGHTERS; ++i) {
        AiController *brain = &brains[i];
        SharedPlayer *player = &players[i];
        const int node = i * 3;
        brain->player = player;
        brain->state = BEHAVIOR_ROAM;
        brain->current = brain->previous = brain->goal = brain->mode = node;
        brain->routeGoal = brain->previousPortalLink = brain->fallback = -1;
        Scaled_ClearNodeQueue(brain);
        Nav_ResetStall(brain);
        player->aiController = brain;
        player->record = &records[i];
        player->playerIndex = i;
        player->computerControlled = 1;
        player->health = HEALTH;
        player->next = i + 1 < FIGHTERS ? &players[i + 1] : 0;
        player->actor.behavior.animation = player;
        player->actor.flags = OF_PLAYER;
        player->actor.motionState = GROUND;
        player->actor.position0 = place_of(node);
        player->actor.yaw = PI;
    }
    g_gameSession.menu[0].m_ActiveList.head = players;
    g_gameSession.menu[0].m_ActiveList.count = counted;
    clear_ground = 300.0f;
    for (int i = 0; i < SECTORS; ++i) clear_way[i] = FAR_SIDE;
    hidden = in_match = false;
    random_state = 7;
    draws = 0;
    step = 0;
}

/** Lets a bot see some fighters, each as far as told. */
static void see(AiController *brain, int count, const int *seats, const s32 *distances)
{
    brain->candidateCount = count;
    for (int i = 0; i < count; ++i) {
        brain->candidates[i] = &players[seats[i]];
        brain->candidateAccepted[i] = 1;
        brain->candidateDistances[i] = distances[i];
    }
}

static void test_match_of_four(void)
{
    static const int seats[] = {1, 2};
    static const s32 distances[] = {900, 1000};
    reset(ORIGINAL);
    brains[2].target = brains[3].target = brains[4].target = &players[1];
    players[1].actor.position0 = players[0].actor.position0;
    players[1].actor.position0.x += 60.0f;
    players[0].liftInput = 0.7f;
    players[0].strafe = -0.3f;
    Test_Check(!Nav_IsCrowd(), "four fighters are no crowd");
    Nav_KeepApart(&brains[0]);
    Test_Check(players[0].liftInput == 0.7f && players[0].strafe == -0.3f, "their steps are their own");
    Nav_AddCrowdCosts(&brains[0]);
    for (int i = 0; i < NODES; ++i) Test_Check(nodes[i].extra == 0.0f, "a route costs what it did");
    see(&brains[0], 2, seats, distances);
    (void)Target_UpdateTargetSelection(&brains[0]);
    Test_Check(brains[0].target == &players[1], "a bot takes the nearest target");
    Nav_ChooseNewRoamingGoal(&brains[0]);
    Test_Check(draws == 1, "a goal takes one random number");
}

static void test_costs(void)
{
    reset(FIGHTERS);
    for (int i = 1; i < FIGHTERS; ++i) players[i].health = 0;
    players[1].health = HEALTH;
    brains[1].current = 1;
    brains[1].queue[0] = 2;
    brains[1].routeGoal = 3;
    Nav_AddCrowdCosts(&brains[0]);
    Test_Check(nodes[1].extra > 0.0f && nodes[2].extra == nodes[1].extra && nodes[3].extra == nodes[1].extra,
               "the node, the next node and the goal of another bot cost more");
    Test_Check(nodes[0].extra == 0.0f && nodes[6].extra == 0.0f, "the bot's own node and a dead one's do not");

    /* From corner to corner of one square there are two ways of one length. The search takes the free one. */
    for (int blocked = 1; blocked <= WIDE; blocked += WIDE - 1) {
        brains[1].current = blocked;
        brains[1].queue[0] = brains[1].routeGoal = -1;
        brains[0].current = 0;
        brains[0].mode = WIDE + 1;
        brains[0].routeGoal = -1;
        (void)Nav_RebuildRequestedGoalRoute(&brains[0]);
        Test_Check(brains[0].queue[0] == (blocked == 1 ? WIDE : 1), "a route goes round a node that is taken");
    }
}

static void test_room(void)
{
    reset(FIGHTERS);
    for (int i = 2; i < FIGHTERS; ++i) players[i].health = 0;
    players[1].actor.position0 = place_of(0);
    Test_Check(Nav_CrowdRoomAt(&brains[0], 1) == GAP, "the room is the way to the nearest fighter");
    brains[1].routeGoal = 2;
    Test_Check(Nav_CrowdRoomAt(&brains[0], 2) == 0.0f, "a node another bot heads for has none");
    f32 crowded = 0.0f, single = 0.0f;
    for (int i = 0; i < 64; ++i) {
        g_gameSession.menu[0].m_ActiveList.count = FIGHTERS;
        Nav_ChooseNewRoamingGoal(&brains[0]);
        crowded += Nav_CrowdRoomAt(&brains[0], brains[0].goal);
        g_gameSession.menu[0].m_ActiveList.count = ORIGINAL;
        Nav_ChooseNewRoamingGoal(&brains[0]);
        single += Nav_CrowdRoomAt(&brains[0], brains[0].goal);
    }
    Test_Check(crowded > 1.2f * single, "a bot of a crowd roams to where there is room");
}

/** Puts the second fighter beside the first, who looks and walks along z, and keeps them apart. */
static void beside(f32 x, f32 z)
{
    reset(FIGHTERS);
    for (int i = 2; i < FIGHTERS; ++i) players[i].health = 0;
    players[1].actor.position0 = players[0].actor.position0;
    players[1].actor.position0.x += x;
    players[1].actor.position0.z += z;
    players[0].liftInput = 1.0f;
}

static void test_steps(void)
{
    beside(80.0f, 0.0f);
    Nav_KeepApart(&brains[0]);
    Test_Check(players[0].strafe < -0.4f && players[0].liftInput > 0.9f, "a bot walks on and away from one at its right");
    Nav_EndStepAside(&brains[0]);
    Test_Check(players[0].strafe == 0.0f && players[0].liftInput == 1.0f, "the next frame starts from its own step");

    beside(0.0f, 80.0f);
    Nav_KeepApart(&brains[0]);
    Test_Check(players[0].strafe > 0.4f && players[0].liftInput < 0.5f, "it passes one in its way on the right");
    beside(0.0f, 0.0f);
    Nav_KeepApart(&brains[0]);
    Test_Check(isfinite(players[0].strafe) && isfinite(players[0].liftInput) && brains[0].steppedAside, "two in one spot part");

    for (int kind = 0; kind < 7; ++kind) {
        beside(kind == 6 ? 760.0f : 80.0f, 0.0f);
        if (kind == 0) clear_ground = 0.0f;
        if (kind == 1) players[0].actor.motionState = (s32)((u32)players[0].actor.motionState | (u32)CLIMBING);
        if (kind == 2) players[0].actor.motionState = 0;
        if (kind == 3) brains[0].queue[0] = 1, brains[0].holdMovement = 1;
        if (kind == 4) brains[0].target = &players[1];
        if (kind == 5) players[1].actor.position0.y = 200.0f;
        Nav_KeepApart(&brains[0]);
        Test_Check(players[0].strafe == 0.0f && players[0].liftInput == 1.0f && !brains[0].steppedAside,
                   "no step where there is no ground, on a ladder, in the air, at a lift, from the target, one on another floor or a "
                   "far one");
    }
}

static bool steps_aside(void)
{
    Nav_KeepApart(&brains[0]);
    return brains[0].steppedAside != 0;
}

/** The bot walks along z beside a fighter at its right, so the push goes to -x and the step that comes of it between the two. */
static void test_walls(void)
{
    enum { PUSH = 6, TURNED = 7 };
    for (step = 0; step < 2; ++step) {
        const u64 now = step;
        beside(80.0f, 0.0f);
        step = now;
        clear_way[TURNED] = clear_way[PUSH] = 60.0f;
        brains[0].reach[TURNED] = brains[0].clearance[TURNED] = FAR_SIDE;
        Test_Check(!steps_aside() && players[0].strafe == 0.0f && players[0].liftInput == 1.0f,
                   "no step into a wall, whatever an old look said, on every frame");
        beside(80.0f, 0.0f);
        step = now;
        clear_way[TURNED] = 60.0f;
        Test_Check(steps_aside() && players[0].strafe < -0.9f && fabsf(players[0].liftInput) < 0.1f,
                   "it goes along the wall, away from the other");
        beside(80.0f, 0.0f);
        step = now;
        clear_way[PUSH] = 60.0f;
        Test_Check(steps_aside(), "the way the bot will go counts and not the way it is pushed");
        beside(80.0f, 0.0f);
        step = now;
        hidden = true;
        Test_Check(!steps_aside(), "nobody behind a wall pushes");
    }
    step = 0;
    beside(80.0f, 0.0f);
    brains[0].stalled = 1;
    Test_Check(!steps_aside(), "a stalled bot is let go its way");
    beside(80.0f, 0.0f);
    brains[0].stallEscapeFrames = 5;
    Test_Check(!steps_aside(), "and so is one that steps away from a stall");
}

/** Walks a routed bot to and fro along a wall, further than the narrow circle of the watch, and counts its escapes. */
static int rub(int counted, int frames)
{
    reset(counted);
    AiController *brain = &brains[0];
    brain->mode = brain->goal = WIDE - 1;
    brain->queue[0] = 1;
    int escapes = 0;
    for (int i = 0; i < frames; ++i) {
        const int phase = i % 40;
        players[0].actor.position0.x = 12.0f * (f32)(phase < 20 ? phase : 40 - phase);
        const s32 before = brain->stallAttempts;
        Nav_WatchRouteProgress(brain);
        escapes += brain->stallAttempts > before;
    }
    return escapes;
}

static void test_rubs_a_wall(void)
{
    Test_Check(rub(FIGHTERS, 140) == 0, "a bot of a crowd may turn back for a while");
    Test_Check(rub(FIGHTERS, 160) == 1 && brains[0].stalledTo == 1, "then it leaves the wall it rubs along and that link");
    Test_Check(rub(ORIGINAL, 1000) == 0 && brains[0].lingerFrames == 0, "in a match of four nothing watches for that");

    reset(FIGHTERS);
    brains[0].mode = WIDE - 1;
    brains[0].holdMovement = 1;
    for (int i = 0; i < 600; ++i) Nav_WatchRouteProgress(&brains[0]);
    Test_Check(brains[0].stallAttempts == 0, "a bot may wait for a lift");
}

/** Lets a bot fight for a second and a half with the stick held ahead, and moves its body as told. */
static void press(int counted, f32 stick, f32 moves)
{
    enum { PRESSED = 45, AHEAD = 0 };
    beside(0.0f, 700.0f);
    g_gameSession.menu[0].m_ActiveList.count = counted;
    brains[0].target = &players[1];
    brains[0].visible = 1;
    brains[0].state = BEHAVIOR_RANGED_COMBAT;
    clear_way[AHEAD] = 0.0f;
    for (int i = 0; i < PRESSED; ++i) {
        Nav_EndStepAside(&brains[0]);
        players[0].liftInput = stick;
        players[0].strafe = 0.0f;
        players[0].actor.position0.z += moves;
        Nav_WatchFight(&brains[0]);
        Nav_KeepApart(&brains[0]);
    }
}

static void test_fights_at_a_wall(void)
{
    press(FIGHTERS, 1.0f, 0.0f);
    Test_Check(brains[0].stallEscapeFrames > 0 && players[0].strafe > 0.9f && fabsf(players[0].liftInput) < 0.1f,
               "a bot that fights against a wall steps to its side");
    Nav_EndStepAside(&brains[0]);
    Test_Check(players[0].liftInput == 1.0f && players[0].strafe == 0.0f, "its fight keeps its own stick");
    players[0].actor.position0.x += 120.0f;
    Nav_WatchFight(&brains[0]);
    Test_Check(brains[0].stallEscapeFrames == 0 && brains[0].stalled == 0, "it fights on once it is clear");

    press(FIGHTERS, 1.0f, 10.0f);
    Test_Check(brains[0].stallAttempts == 0, "one that gets on is left alone");
    press(FIGHTERS, 0.0f, 0.0f);
    Test_Check(brains[0].stallAttempts == 0, "and so is one that stands and shoots");
    press(ORIGINAL, 1.0f, 0.0f);
    Test_Check(brains[0].stallAttempts == 0 && brains[0].pressFrames == 0 && players[0].liftInput == 1.0f,
               "a fight of four is as it was");
}

/** What one match came to. */
typedef struct Outcome { Sv_BotSpreadMeans means; u64 blocks, deaths; f64 touch; int pressed; } Outcome;

static const f32 SEES = 1536.0f, SHOOTS = 1000.0f, STRIDE = 16.0f, BODY = 80.0f, DOOR = 120.0f;
/* A hit is what gives a fighter about the fifteen seconds of life that sixteen bots have on a small arena of the game. */
enum { FRAMES = 1800, HIT = 40, DOWN = 60, SEEDS = 12,
    AT_WALL = 90 }; /* three seconds: two until the watch of a route finds a stall and one to step away */

static void find_node(AiController *brain, const CVector3 *at)
{
    const int x = (int)fminf(fmaxf(roundf(at->x / GAP), 0.0f), (f32)(WIDE - 1));
    const int z = (int)fminf(fmaxf(roundf(at->z / GAP), 0.0f), (f32)(DEEP - 1));
    if (z * WIDE + x == brain->current) return;
    brain->previous = brain->current;
    brain->current = z * WIDE + x;
}

/** Tells whether the wall stands between two places. A straight way through a door is free. */
static bool is_walled(const CVector3 *from, const CVector3 *to)
{
    const f32 wall = GAP * ((f32)WALL - 0.5f);
    if ((from->x < wall) == (to->x < wall)) return false;
    const f32 z = from->z + (to->z - from->z) * (wall - from->x) / (to->x - from->x);
    for (int row = 0; row < DEEP; ++row)
        if (is_door(row) && fabsf(z - GAP * (f32)row) < DOOR) return false;
    return true;
}

/** Tells whether a place is in the arena. */
static bool is_inside(const CVector3 *at)
{
    return at->x >= 0.0f && at->z >= 0.0f && at->x <= GAP * (f32)(WIDE - 1) && at->z <= GAP * (f32)(DEEP - 1);
}

/** Rolls the squared distance a bot keeps in its next fight: one in three is a close one. */
static void roll_fight(AiController *brain)
{
    const bool close = Graphu64_NextRandom() % 3 == 0;
    brain->distance2E0 = close ? Graphu64_NextRandom() % 32400 + 10000 : Graphu64_NextRandom() % 250000 + 360000;
}

static void look_around(AiController *brain, const SharedPlayer *player)
{
    int seats[FIGHTERS];
    s32 distances[FIGHTERS];
    int count = 0;
    for (int i = 0; i < FIGHTERS; ++i) {
        const f32 away = Graphu64_GetPointDistance((void *)&player->actor.position0, &players[i].actor.position0);
        if (&players[i] == player || players[i].health <= 0 || away >= SEES) continue;
        if (is_walled(&player->actor.position0, &players[i].actor.position0)) continue;
        seats[count] = i;
        distances[count++] = (s32)away;
    }
    see(brain, count, seats, distances);
    const void *before = brain->target;
    (void)Target_UpdateTargetSelection(brain);
    if (brain->target && brain->target != before) roll_fight(brain);
    brain->state = brain->target ? BEHAVIOR_RANGED_COMBAT : BEHAVIOR_ROAM;
}

static void face(SharedPlayer *player, const CVector3 *at)
{
    player->actor.yaw = atan2f(at->x - player->actor.position0.x, at->z - player->actor.position0.z) + PI;
}

/** One think frame: a bot shoots the target it is near, else it walks to it or roams. */
static void think(AiController *brain, SharedPlayer *player)
{
    Nav_EndStepAside(brain);
    player->liftInput = player->strafe = player->stick = 0.0f;
    find_node(brain, &player->actor.position0);
    look_around(brain, player);
    SharedPlayer *target = brain->target;
    const f32 away = target ? Graphu64_GetPointDistance(&player->actor.position0, &target->actor.position0) : INFINITY;
    if (target && away < SHOOTS && !is_walled(&player->actor.position0, &target->actor.position0)) {
        target->health -= HIT;
        target->aiController->lastAttacker = player;
        target->aiController->attackedSeconds = 5.0f / 3.0f;
        face(player, &target->actor.position0);
        player->liftInput = away * away > (f32)brain->distance2E0 ? 1.0f : -1.0f;
        player->strafe = (step / 15u + (u64)player->playerIndex) % 2u ? 0.6f : -0.6f;
        brain->queue[0] = -1;
        brain->visible = 1;
    } else {
        brain->visible = 0;
        if (target) brain->mode = target->aiController->current;
        else if (brain->current == brain->goal) Nav_ChooseNewRoamingGoal(brain);
        else brain->mode = brain->goal;
        (void)Nav_RebuildRequestedGoalRoute(brain);
        Nav_SteerAlongRoute(brain);
        face(player, &brain->destination);
        Nav_UpdatePlayerSteering(brain);
    }
    brain->attackedSeconds = fmaxf(0.0f, brain->attackedSeconds - 1.0f / 30.0f);
    Nav_WatchFight(brain);
    Nav_KeepApart(brain);
}

/** Moves a body by its stick. Another body it would run into stops it. Tells whether the wall did. */
static bool move(SharedPlayer *player)
{
    const f32 ahead = player->actor.yaw - PI;
    f32 x = sinf(ahead) * player->liftInput + cosf(ahead) * player->strafe;
    f32 z = cosf(ahead) * player->liftInput - sinf(ahead) * player->strafe;
    const f32 length = fmaxf(1.0f, hypotf(x, z));
    CVector3 next = player->actor.position0;
    next.x = fminf(fmaxf(next.x + x / length * STRIDE, 0.0f), GAP * (f32)(WIDE - 1));
    next.z = fminf(fmaxf(next.z + z / length * STRIDE, 0.0f), GAP * (f32)(DEEP - 1));
    if (is_walled(&player->actor.position0, &next)) return true;
    for (int i = 0; i < FIGHTERS; ++i) {
        CVector3 *other = &players[i].actor.position0;
        if (&players[i] == player || players[i].health <= 0) continue;
        const f32 after = Graphu64_GetPointDistance(&next, other);
        if (after < BODY && after < Graphu64_GetPointDistance(&player->actor.position0, other)) return false;
    }
    player->actor.position0 = next;
    return false;
}

static void respawn(AiController *brain, SharedPlayer *player)
{
    if (++player->lapTimer < DOWN) return;
    player->lapTimer = 0;
    player->health = HEALTH;
    player->actor.position0 = place_of(Graphu64_NextRandom() % NODES);
    find_node(brain, &player->actor.position0);
    brain->previous = brain->current;
    brain->goal = brain->mode = brain->current;
    brain->routeGoal = -1;
    brain->target = brain->lastAttacker = 0;
    Scaled_ClearNodeQueue(brain);
    Nav_ResetStall(brain);
}

static Outcome play(int counted, u32 seed)
{
    static Sv_BotSpread spread;
    spread = (Sv_BotSpread){0};
    int against[FIGHTERS] = {0}, longest = 0;
    reset(counted);
    in_match = true;
    random_state = seed;
    for (int frame = 0; frame < FRAMES; ++frame) {
        Sv_BotPlace places[COM_SEAT_MAX] = {0};
        ++step;
        for (int i = 0; i < FIGHTERS; ++i) {
            if (players[i].health <= 0) {
                respawn(&brains[i], &players[i]);
                continue;
            }
            think(&brains[i], &players[i]);
            against[i] = move(&players[i]) ? against[i] + 1 : 0;
            if (against[i] > longest) longest = against[i];
        }
        for (int i = 0; i < FIGHTERS; ++i) {
            const CVector3 *at = &players[i].actor.position0;
            places[i] = (Sv_BotPlace){.alive = players[i].health > 0, .at = {at->x, at->y, at->z}};
        }
        Sv_BotSpreadStep(&spread, places);
    }
    return (Outcome){Sv_BotSpreadRead(&spread), spread.blocks, spread.deaths, (f64)spread.contact, longest};
}

static void add(Outcome *sum, Outcome one)
{
    sum->means.nearest += one.means.nearest / SEEDS;
    sum->means.largest += one.means.largest / SEEDS;
    sum->means.packed += one.means.packed / SEEDS;
    sum->means.zones += one.means.zones / SEEDS;
    sum->blocks += one.blocks;
    sum->deaths += one.deaths;
    sum->touch += one.touch;
    if (one.pressed > sum->pressed) sum->pressed = one.pressed;
}

static void print(const char *name, const Outcome *sum)
{
    printf("bot_crowd: %s: nearest %.2f m, largest cluster %.2f, in a pack %.1f%%, zones %.2f, blocks %llu, touch %.0f, deaths %llu, against the wall %d\n",
           name, sum->means.nearest, sum->means.largest, 100.0 * sum->means.packed, sum->means.zones,
           (unsigned long long)sum->blocks, sum->touch, (unsigned long long)sum->deaths, sum->pressed);
}

static void test_match(void)
{
    Outcome before = {0}, after = {0};
    for (u32 seed = 1; seed <= SEEDS; ++seed) {
        add(&before, play(ORIGINAL, seed));
        add(&after, play(FIGHTERS, seed));
    }
    print("rules asleep", &before);
    print("crowd rules", &after);
    /* Two bots in a close fight stand two to four metres apart by design, so the nearest distance is shown and not judged. */
    Test_Check(before.means.packed > 0.03, "without the rules the fighters pile up");
    Test_Check(2.0 * after.means.packed < before.means.packed, "with them less than half as many stand in a pack");
    Test_Check(after.means.largest < before.means.largest, "the largest cluster is smaller");
    Test_Check(after.means.zones > before.means.zones, "they fill more zones");
    Test_Check(after.touch < before.touch, "their bodies touch less");
    Test_Check(after.pressed <= AT_WALL, "nobody walks against the wall for longer than three seconds");
    Test_Check(4 * after.deaths >= 3 * before.deaths, "and they fight about as much");
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "match") == 0) {
        test_match();
    } else {
        test_match_of_four();
        test_costs();
        test_room();
        test_steps();
        test_walls();
        test_rubs_a_wall();
        test_fights_at_a_wall();
    }
    puts("bot_crowd: ok");
    return 0;
}
