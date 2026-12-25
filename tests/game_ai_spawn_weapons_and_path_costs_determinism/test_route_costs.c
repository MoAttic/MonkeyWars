/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which of two ways the route search takes: distance, height, the costs laid on nodes, closed links
 * and ties. */
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "fixture.h"

static Level level;
static AiController *bot;

/* Two ways from node 0 to node 3, through node 1 and through node 2. */
static void diamond(f32 upHeight, f32 upSide, f32 downSide, u16 downFlags, u16 upItem) {
    reset_globals(1);
    level_begin(&level, 0xA5);
    add_node(&level, 0.0f, 0.0f, 0.0f, 0, 0);
    add_node(&level, 100.0f, upHeight, upSide, 0, upItem);
    add_node(&level, 100.0f, 0.0f, downSide, downFlags, 0);
    add_node(&level, 200.0f, 0.0f, 0.0f, 0, 0);
    add_link(&level, 0, 1, TWO_WAY);
    add_link(&level, 0, 2, TWO_WAY);
    add_link(&level, 1, 3, TWO_WAY);
    add_link(&level, 2, 3, TWO_WAY);
    bot = spawn_bot(&level, 0, (BotSpawn){1, 0, weapon_of_class(0, 1)});
    bot->mode = bot->goal = 3;
}

/* Node 1 lies 300 above the floor, so its way is longer than the one that swings 150 aside through
 * node 2. */
static void climb_or_swing(u16 downFlags, u16 upItem) {
    diamond(300.0f, 0.0f, 150.0f, downFlags, upItem);
}

static int route_through(void) {
    (void)Nav_RebuildRequestedGoalRoute(bot);
    Test_Check(bot->queue[1] == 3 && bot->queue[2] == -1,
               "the route has two steps and ends at the goal");
    return bot->queue[0];
}

static void test_distance_and_height(void) {
    diamond(0.0f, 100.0f, 150.0f, 0, 0);
    Test_Check(route_through() == 1, "the shorter way wins");
    diamond(0.0f, 150.0f, 100.0f, 0, 0);
    Test_Check(route_through() == 2, "the shorter way wins on either side");
    climb_or_swing(0, 0);
    Test_Check(route_through() == 2, "height counts as distance");
}

static void test_node_costs(void) {
    climb_or_swing(POINT_PENALTY, 0);
    Test_Check(route_through() == 1, "a penalised node is walked round");

    static struct Shared_Particle hazard;
    static const int types[] = {1026, 1028, 1035, 1039};
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
        climb_or_swing(0, 0);
        memset(&hazard, 0, sizeof hazard);
        hazard.inst.type = (u16)types[i];
        hazard.inst.pos = level.points.records[2].position;
        ((struct EffectSystem *)&g_world.batchSlotPool)->lists[0].head = (void *)&hazard;
        Test_Check(route_through() == 1, "a placed hazard is walked round");
    }

    climb_or_swing(0, 0);
    level.nodes[2].ticks = 100;
    Test_Check(route_through() == 2, "tick costs count only when the bot asks for them");
    climb_or_swing(0, 0);
    level.nodes[2].ticks = 100;
    bot->behaviorStateWordB = 1;
    Test_Check(route_through() == 1, "a bot that counts tick costs avoids the costly node");

    climb_or_swing(0, 0);
    static LevelActor enemyActor;
    AiController *enemy = spawn_bot(&level, 1, (BotSpawn){1, 2, weapon_of_class(0, 1)});
    enemyActor.behavior.animation = (void *)&level.players[1];
    bot->candidates[0] = &enemyActor;
    bot->behaviorStateWordA = 1;
    Test_Check(enemy->current == 2 && route_through() == 1,
               "a bot that avoids others walks round one");

    climb_or_swing(0, HEALTH_SMALL);
    Test_Check(route_through() == 2, "an item does not bend a route unasked");
    climb_or_swing(0, HEALTH_SMALL);
    bot->behaviorResetFlag = 1;
    Test_Check(route_through() == 1, "a bot drawn to items goes past one");
}

static void test_blocked_links(void) {
    static const int closed[] = {CLOSED_A, CLOSED_B};
    for (size_t i = 0; i < sizeof closed / sizeof closed[0]; i++) {
        diamond(0.0f, 150.0f, 100.0f, 0, 0);
        level.links.records[1].kind = (u8)closed[i];
        Test_Check(route_through() == 1, "a closed link is not walked");
    }

    diamond(0.0f, 150.0f, 100.0f, 0, 0);
    level.links.records[1] = (NavigationPortal){2, 0, ONE_WAY};
    Test_Check(route_through() == 1, "a one way link is not walked backwards");
    diamond(0.0f, 150.0f, 100.0f, 0, 0);
    level.links.records[1].kind = ONE_WAY;
    Test_Check(route_through() == 2, "a one way link is walked forwards");

    diamond(0.0f, 100.0f, 150.0f, 0, 0);
    level.links.records[0].kind = CLOSED_A;
    level.links.records[1].kind = CLOSED_A;
    (void)Nav_RebuildRequestedGoalRoute(bot);
    Test_Check(route_is(bot->queue, -1, -1, -1, -1) && bot->routeGoal == -1,
               "no open way gives no route");
    Test_Check(bot->mode == 0 && bot->goal == 0, "a roaming bot drops a goal it cannot reach");

    diamond(0.0f, 100.0f, 2000.0f, 0, 0);
    Test_Check(route_through() == 1, "a long way round loses while it is walked");
    diamond(0.0f, 100.0f, 2000.0f, 0, 0);
    level.links.records[1].kind = TELEPORT;
    level.links.records[3].kind = TELEPORT;
    Test_Check(route_through() == 2, "a teleport costs no distance");
}

static void test_ties(void) {
    for (unsigned run = 0; run < 8U; run++) {
        diamond(0.0f, 100.0f, -100.0f, 0, 0);
        if (run & 1U) {
            const NavigationPortal first = level.links.records[0];
            level.links.records[0] = level.links.records[1];
            level.links.records[1] = first;
        }
        if (run & 2U) {
            const NavigationPortal last = level.links.records[2];
            level.links.records[2] = level.links.records[3];
            level.links.records[3] = last;
        }
        Test_Check(route_through() == 1,
                   "equal ways go through the node listed first, whatever the link order");
    }
}

/**
 * Runs the route cost checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    test_distance_and_height();
    test_node_costs();
    test_blocked_links();
    test_ties();
    puts("ai route costs: ok");
    return 0;
}
