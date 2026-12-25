/* SPDX-License-Identifier: GPL-3.0-or-later */
/* When a bot turns to health or ammunition, which item it then goes for and which items it passes
 * over. */
#include "fixture.h"

enum { HEALTH_ONE = 256 };

static Level level;

/* One bot alone on one node, armed with a weapon of an ammunition class that is full. */
static AiController *lone_bot(int tier, int ammoClass) {
    reset_globals(1);
    level_begin(&level, 0xA5);
    add_node(&level, 0.0f, 0.0f, 0.0f, 0, 0);
    AiController *bot = spawn_bot(&level, 0, (BotSpawn){tier, 0, weapon_of_class(ammoClass, 1)});
    level.players[0].ammo[ammoClass] = AMMO_CAPACITY;
    return bot;
}

/* The first health percentage a tier does not rush for: (1 - aggression) * 80, aggression 0.47
 * scaled by the tier. */
static void test_health_urgency(void) {
    static const int threshold[3] = {46, 42, 38};

    for (int tier = 0; tier < 3; tier++) {
        AiController *bot = lone_bot(tier, 0);
        level.players[0].health = (threshold[tier] - 1) * HEALTH_ONE;
        Test_Check(Nav_SelectPlayerState(bot) == 1, "the chooser is done");
        Test_Check(bot->state == STATE_SEEK && bot->routeState == GOAL_HEALTH,
                   "low health sends a bot for health");

        bot = lone_bot(tier, 0);
        level.players[0].health = threshold[tier] * HEALTH_ONE;
        (void)Nav_SelectPlayerState(bot);
        Test_Check(bot->state != STATE_SEEK && bot->routeState == GOAL_NONE,
                   "health at the threshold is not urgent");
    }

    AiController *bot = lone_bot(1, 0);
    g_gameSettings.counters.enabled = 1;
    level.records[0].controlMode = 1;
    level.players[0].health = HEALTH_ONE;
    (void)Nav_SelectPlayerState(bot);
    Test_Check(bot->state != STATE_SEEK, "a campaign computer player never breaks off for health");
}

static void test_ammo_urgency(void) {
    static const int goal[3] = {GOAL_BULLETS, GOAL_ENERGY, GOAL_EXPLOSIVE};

    for (int ammoClass = 0; ammoClass < 3; ammoClass++) {
        AiController *bot = lone_bot(1, ammoClass);
        level.players[0].ammo[ammoClass] = AMMO_CAPACITY / 10 - 1;
        (void)Nav_SelectPlayerState(bot);
        Test_Check(bot->state == STATE_SEEK && bot->routeState == goal[ammoClass],
                   "under a tenth of the capacity sends a bot for the class of its weapon");

        bot = lone_bot(1, ammoClass);
        level.players[0].ammo[ammoClass] = AMMO_CAPACITY / 10;
        (void)Nav_SelectPlayerState(bot);
        Test_Check(bot->state != STATE_SEEK, "a tenth of the capacity is not urgent");
    }

    AiController *bot = lone_bot(1, 0);
    level.players[0].health = HEALTH_ONE;
    level.players[0].ammo[0] = 0;
    (void)Nav_SelectPlayerState(bot);
    Test_Check(bot->routeState == GOAL_HEALTH, "health comes before ammunition");

    /* The weapon still has a tenth, but the three common classes are nearly empty. */
    bot = lone_bot(1, 0);
    level.definition.character.caps[0] = 9;
    level.players[0].ammo[0] = 9;
    level.players[0].ammo[1] = 0;
    level.players[0].ammo[2] = 0;
    bot->state = 3;
    (void)Nav_SelectPlayerState(bot);
    Test_Check(bot->state == STATE_SEEK && bot->routeState == GOAL_ANY_AMMO,
               "an empty pack sends a bot for any ammo");

    bot = lone_bot(1, 0);
    bot->state = STATE_SEEK;
    (void)Nav_SelectPlayerState(bot);
    Test_Check(bot->state == STATE_ROAM, "a supplied bot stops seeking");
}

/* A line of nodes 100 apart. The bot starts on node 0 and the items lie further along. */
static AiController *line_with(const u16 *items, int count, int goalClass) {
    reset_globals(1);
    level_begin(&level, 0x5A);
    for (int i = 0; i < count; i++) {
        add_node(&level, 100.0f * (f32)i, 0.0f, 0.0f, 0, items[i]);
        if (i > 0)
            add_link(&level, i - 1, i, TWO_WAY);
    }
    AiController *bot = spawn_bot(&level, 0, (BotSpawn){1, 0, weapon_of_class(0, 1)});
    bot->routeState = goalClass;
    return bot;
}

static bool heads_for(const AiController *bot, int node) {
    return bot->mode == node && bot->routeObject == &level.items[node];
}

static void test_item_choice(void) {
    static const u16 items[] = {0, HEALTH_SMALL, BULLETS, ENERGY, EXPLOSIVE};
    static const struct {
        int goal, node;
    } wanted[] = {
        {GOAL_HEALTH, 1},   {2, 1}, {GOAL_BULLETS, 2}, {GOAL_ENERGY, 3}, {GOAL_EXPLOSIVE, 4},
        {GOAL_ANY_AMMO, 2}, {0, 1}};

    for (size_t i = 0; i < sizeof wanted / sizeof wanted[0]; i++) {
        AiController *bot = line_with(items, 5, wanted[i].goal);
        (void)Nav_SelectPickupGoal(bot);
        Test_Check(heads_for(bot, wanted[i].node),
                   "a goal class picks the nearest item of its ids");
        Test_Check(bot->queue[0] == 1 && bot->queue[wanted[i].node - 1] == wanted[i].node,
                   "the route leads there");
    }

    AiController *bot = line_with(items, 5, 3);
    (void)Nav_SelectPickupGoal(bot);
    Test_Check(bot->routeObject == 0 && bot->routeState == GOAL_NONE,
               "a class the level lacks is given up");

    bot = line_with(items, 5, GOAL_NONE);
    (void)Nav_SelectPickupGoal(bot);
    Test_Check(bot->routeObject == 0 && bot->mode == 0, "a bot with no want picks nothing");

    bot = line_with(items, 5, GOAL_EXPLOSIVE);
    bot->routeObject = &level.items[1];
    (void)Nav_SelectPickupGoal(bot);
    Test_Check(bot->routeObject == &level.items[1] && bot->mode == 0,
               "a bot keeps the item it is after");
}

static void test_collected_items(void) {
    static const u16 items[] = {0, HEALTH_SMALL, 0, HEALTH_LARGE};

    AiController *bot = line_with(items, 4, GOAL_HEALTH);
    level.items[1].behavior.actionTimer = 0;
    (void)Nav_SelectPickupGoal(bot);
    Test_Check(heads_for(bot, 3), "a taken item is passed over for one that is there");

    /* With every item taken the bot goes to wait at the nearest. */
    bot = line_with(items, 4, GOAL_HEALTH);
    level.items[1].behavior.actionTimer = 0;
    level.items[3].behavior.actionTimer = 0;
    (void)Nav_SelectPickupGoal(bot);
    Test_Check(heads_for(bot, 1), "with nothing there the nearest item spot is taken");
}

static void test_unreachable_items(void) {
    static const u16 items[] = {0, HEALTH_SMALL, 0, HEALTH_LARGE};

    AiController *bot = line_with(items, 4, GOAL_HEALTH);
    level.links.records[0].kind = CLOSED_A;
    (void)Nav_SelectPickupGoal(bot);
    Test_Check(bot->routeObject == 0 && bot->routeState == GOAL_NONE && bot->mode == 0,
               "items behind a closed link are not chosen");
    Test_Check(route_is(bot->queue, -1, -1, -1, -1), "no route is left behind");

    /* The near item is cut off, the far one has its own way round. */
    bot = line_with(items, 4, GOAL_HEALTH);
    level.links.records[0].kind = CLOSED_B;
    add_link(&level, 0, 2, TWO_WAY);
    level.links.records[1].kind = CLOSED_B;
    (void)Nav_SelectPickupGoal(bot);
    Test_Check(heads_for(bot, 3), "a cut off item gives way to a reachable one");
}

/**
 * Runs the pickup seeking checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    test_health_urgency();
    test_ammo_urgency();
    test_item_choice();
    test_collected_items();
    test_unreachable_items();
    puts("ai pickup seeking: ok");
    return 0;
}
