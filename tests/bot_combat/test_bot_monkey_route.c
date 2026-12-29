/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The monkey of Frag Tag jumps onto a platform that waits for it. In an arena without one it flees from point to point and never
 * hops on the spot. The real route of the monkey and the real choice of a roaming goal run over four points. */
#include "AI/NAV/BEHAVIOR_STATE.H"
#include "AI/NAV/JUMPROUTE.H"
#include "AI/NAV/ROAM.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"
#include "PORT/MATCH_ROLES.H"
#include "test_check.h"

#include <string.h>

enum { POINTS = 4, JUMP = 0x10, SWIMS = 0x1000, HAS_OBJECT = 1, TAG_PLATFORM = 1614, OTHER_OBJECT = 3012, LONGEST_WAIT = 105 };

CNavData g_navigationGraph;
f32 g_timedJumpRouteArrivalDistance = 102.399994f;

static struct { s32 stride, count; NavigationPoint records[POINTS]; } points;
static NavigationSearchNode nodes[POINTS];
static LevelActor platform;
static AiController brain;
static SharedPlayer player;
static bool monkey;
static f32 distance;
static s32 draws, state_set;

bool G_IsMonkey(const struct Shared_PlayerSettingsRecord *record) { (void)record; return monkey; }
s32 Graphu64_NextRandom(void) { return draws++; }
void Nav_RunBehaviorHandler(void *controller) { (void)controller; }
void Nav_SteerAlongRoute(void *controller) { (void)controller; }
void Nav_UpdatePlayerSteering(void *controller) { (void)controller; }
void Nav_SelectFlaggedRoamingGoal(void *controller) { (void)controller; }
void Scaled_ResetBehaviorState(void *controller) { (void)controller; }
void Scaled_SetBehaviourState(void *controller, s32 state) { (void)controller; state_set = state; }
f32 Scaled_DistanceToNode(void *controller, s32 node) { (void)controller; (void)node; return distance; }
void *Portal_GetGraphPoint(void *graph, s32 index) { (void)graph; return &points.records[index]; }
void *Portal_FindSearchNode(void *graph, s32 key)
{
    (void)graph;
    return key >= 0 && key < POINTS ? &nodes[key] : 0;
}

/** A monkey on point 1 with that point as its goal and an object of some kind on it. */
static void reset(u32 object)
{
    memset(&brain, 0, sizeof brain);
    memset(&player, 0, sizeof player);
    memset(&platform, 0, sizeof platform);
    memset(nodes, 0, sizeof nodes);
    points.stride = (s32)sizeof points.records[0];
    points.count = POINTS;
    for (int i = 0; i < POINTS; ++i) {
        points.records[i] = (NavigationPoint){{(f32)i * 400.0f, 0.0f, 0.0f}, 0};
        nodes[i].key = i;
    }
    points.records[1].attributes = object != 0 ? (u32)HAS_OBJECT << 16U | object : 0U;
    nodes[1].object = object != 0 ? &platform : 0;
    g_navigationGraph = (CNavData){.points = &points, .m_nNavNodes = POINTS};
    brain.player = &player;
    player.aiController = &brain;
    brain.current = brain.goal = brain.mode = 1;
    monkey = true;
    distance = 0.0f;
    draws = 0;
    state_set = -1;
    Nav_InitTimedJumpRoute(&player);
}

/** Thinks for some frames and gives how often the bot pressed jump. The body never moves, unless it follows its goal. */
static int think(int frames, bool walks)
{
    int jumps = 0;
    for (int i = 0; i < frames; ++i) {
        player.actionFlags = 0;
        Nav_UpdateTransientJumpRoute(&player);
        jumps += ((u32)player.actionFlags & (u32)JUMP) != 0U;
        if (walks) brain.current = brain.mode;
    }
    return jumps;
}

static void test_platform(void)
{
    reset(TAG_PLATFORM);
    Test_Check(think(10, false) == 10 && brain.mode == 1, "the monkey jumps onto a platform that waits for it");
    distance = 103.0f;
    Test_Check(think(10, false) == 0 && brain.mode == 1, "but not from afar");
}

static void test_no_platform(void)
{
    static const u32 objects[] = {0, OTHER_OBJECT};
    for (size_t i = 0; i < sizeof objects / sizeof objects[0]; ++i) {
        reset(objects[i]);
        Test_Check(think(1, false) == 0 && brain.mode != 1 && brain.mode == brain.goal, "a point is no platform, so it flees on");
        const s32 next = brain.mode;
        Test_Check(think(1, false) == 0 && brain.mode == next, "it keeps a goal until it is there");
    }
    reset(0);
    Test_Check(think(10 * LONGEST_WAIT, true) <= 10 * LONGEST_WAIT / 45, "it hops no more often than on any way");
}

static void test_used_platform(void)
{
    reset(TAG_PLATFORM);
    platform.behavior.state = 1;
    Test_Check(think(1, false) == 0 && brain.mode != 1, "a platform that was used holds no monkey");
    nodes[1].object = 0;
    brain.mode = brain.current = 1;
    Test_Check(think(1, false) == 0 && brain.mode != 1, "nor does one without its body");
}

static void test_no_goal(void)
{
    static const s32 none[] = {-1, POINTS, 4000};
    for (size_t i = 0; i < sizeof none / sizeof none[0]; ++i) {
        reset(0);
        brain.mode = none[i];
        Test_Check(think(1, false) == 0 && brain.mode >= 0 && brain.mode < POINTS, "a goal off the graph is replaced");
    }
}

static void test_hops(void)
{
    reset(TAG_PLATFORM);
    distance = 1000.0f;
    const int hops = think(20 * LONGEST_WAIT, false);
    Test_Check(hops >= 20 && hops <= 20 * LONGEST_WAIT / 45, "it hops now and then on its way");
    player.actor.motionState = SWIMS;
    Test_Check(think(2 * LONGEST_WAIT, false) == 0, "but not in the water");
}

static void test_freed(void)
{
    reset(TAG_PLATFORM);
    monkey = false;
    Test_Check(think(1, false) == 0 && state_set == BEHAVIOR_ROAM, "a bot that is freed roams");
}

int main(void)
{
    test_platform();
    test_no_platform();
    test_used_platform();
    test_no_goal();
    test_hops();
    test_freed();
    return 0;
}
