/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The roam goal choice in ROAM.c and ROAMGOAL.c reads the navigation graph by its point count alone, as the cartridge
 * does. g_navigationNodeCount is the graph's own count word (navPointCount, the word after navPointSet), and
 * Scene_LoadLevelResources zeroes the point table and its count together when it frees a level, so between two levels
 * (back to back Quickmatch) a bot sees an empty graph and takes the cartridge's no-graph path. A count with no table is
 * not skipped in silence: the count is the whole readiness state. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "AI/NAV/ROAM.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/NAVIGATION_GRAPH.H"
#include "COMMON/SELF.H"

extern void Nav_SelectFlaggedRoamingGoal(void *controller);

CNavData g_navigationGraph;
int g_navigationNodeCount;

static int graph_point_calls;
static int null_table_calls;
static int behavior_reset_calls;
static NavigationPoint valid_points[4];

#if __SIZEOF_POINTER__ > 4
static const void *guest_table[64];
static unsigned guest_table_count;
void *n64c_guest_pointer(u32 word)
{
    if (word < 0x80010000u || (word & 3u)) return NULL;
    unsigned idx = (word - 0x80010000u) >> 2;
    return idx < guest_table_count ? (void *)guest_table[idx] : NULL;
}
u32 n64c_guest_word(const void *host)
{
    if (!host) return 0u;
    for (unsigned i = 0; i < guest_table_count; ++i)
        if (guest_table[i] == host) return 0x80010000u + (i << 2);
    assert(guest_table_count < sizeof guest_table / sizeof guest_table[0]);
    guest_table[guest_table_count] = host;
    return 0x80010000u + (guest_table_count++ << 2);
}
#endif

static s32 rng_counter = 1;
s32 Graphu64_NextRandom(void) { return rng_counter++; }
void Scaled_ResetBehaviorState(void *actor) { (void)actor; ++behavior_reset_calls; }
void Nav_RunBehaviorHandler(void *actor) { (void)actor; }
void Nav_SteerAlongRoute(void *actor) { (void)actor; }
void Nav_UpdatePlayerSteering(void *actor) { (void)actor; }

void *Portal_GetGraphPoint(void *table, s32 index)
{
#if __SIZEOF_POINTER__ > 4
    void *base = GUEST_GET(*(N64cGuestPtr *)table, void *);
#else
    void *base = *(void **)table;
#endif
    assert(index >= 0 && index < 4);
    ++graph_point_calls;
    null_table_calls += base == NULL;
    return &valid_points[index];
}

int main(void)
{
    Shared_Actor actorStorage;
    Shared_ActorView entityView;
    Shared_ActorView playerView;
    PlayerProfileStatusView profileStatus;
    NavigationBrainView brain;

    memset(&actorStorage, 0, sizeof actorStorage);
    memset(&entityView, 0, sizeof entityView);
    memset(&playerView, 0, sizeof playerView);
    memset(&profileStatus, 0, sizeof profileStatus);
    memset(&brain, 0, sizeof brain);

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(actorStorage.entity, &entityView);
    GUEST_SET(entityView.owner, &brain);
    GUEST_SET(*(N64cGuestPtr *)&brain, &playerView);
    GUEST_SET(playerView.controls, &profileStatus);
#else
    actorStorage.entity = (void *)&entityView;
    entityView.owner = &brain;
    *(void **)&brain = &playerView;
    playerView.controls = (void *)&profileStatus;
#endif

    /* Case 1: the graph as Scene_LoadLevelResources leaves it between levels, no table and count 0, is never read. */
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    g_navigationGraph.m_nNavNodes = 0;
    g_navigationNodeCount = 0;
    graph_point_calls = 0;

    brain.goal = 0;
    brain.nextNode = 0;
    Nav_InitRoamingWithJumps(&actorStorage);
    assert(graph_point_calls == 0);
    assert(brain.goal == 1 && brain.nextNode == 1);
    assert(behavior_reset_calls == 1);

    brain.node = 1;
    brain.goal = 1;
    brain.jumpTimer = 5;
    Nav_UpdateRoamingWithJumps(&actorStorage);
    assert(graph_point_calls == 0);
    assert(brain.goal == 1 && brain.nextNode == 1);

    brain.goal = 3;
    brain.nextNode = 3;
    Nav_ChooseNewRoamingGoal(&brain);
    assert(graph_point_calls == 0);
    assert(brain.goal == 1 && brain.nextNode == 1);

    /* Flagged mode 12 (ROAMGOAL.c) with NULL pointStorage. */
    profileStatus.display = 1;
    profileStatus.kind = 12;
    brain.goal = 5;
    brain.nextNode = 5;
    Nav_InitRoamingWithJumps(&actorStorage);
    assert(graph_point_calls == 0);
    assert(brain.goal == 0 && brain.nextNode == 0);

    Nav_SelectFlaggedRoamingGoal(&brain);
    assert(graph_point_calls == 0);
    assert(brain.goal == 0 && brain.nextNode == 0);

    /* A count with no table is not skipped: the roam code reads the graph whenever its count says it has points. The
     * loader never leaves this pair, so a graph read here is where a broken load would show. */
    memset(&g_navigationGraph, 0, sizeof g_navigationGraph);
    g_navigationGraph.m_nNavNodes = 4;
    g_navigationNodeCount = 4;
    profileStatus.display = 0;
    graph_point_calls = null_table_calls = 0;
    brain.goal = 0;
    Nav_ChooseNewRoamingGoal(&brain);
    assert(graph_point_calls > 0 && null_table_calls == graph_point_calls);
    graph_point_calls = null_table_calls = 0;
    Nav_SelectFlaggedRoamingGoal(&brain);
    assert(graph_point_calls >= 4 && null_table_calls == graph_point_calls);

    /* Case 2: Valid non-NULL pointStorage still calls Portal_GetGraphPoint normally. */
    memset(valid_points, 0, sizeof valid_points);
    valid_points[2].attributes = 0x08000000u; /* flagged 0x800 in high half */
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_navigationGraph.points, valid_points);
#else
    g_navigationGraph.points = (NavigationBuffer *)valid_points;
#endif
    g_navigationGraph.m_nNavNodes = 4;
    g_navigationNodeCount = 4;
    graph_point_calls = 0;
    profileStatus.display = 0;
    brain.goal = 0;
    Nav_InitRoamingWithJumps(&actorStorage);
    assert(graph_point_calls > 0);

    graph_point_calls = 0;
    Nav_SelectFlaggedRoamingGoal(&brain);
    assert(graph_point_calls == 4);
    assert(brain.goal == 2 && brain.nextNode == 2);

    puts("nav graph null reset ok");
    return 0;
}
