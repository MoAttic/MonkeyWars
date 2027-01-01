/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a bot does next: its state changes, weapon choice, attack weights, timers, respawn and the
 * whole decision loop. */
#include "bot_world.h"

#include <stddef.h>
#include <string.h>

extern s32 Portal_FindNearestPointIndex(CNavData *graph, void *point);
extern s32 Nav_SelectPlayerState(AiController *brain);
extern void Nav_RunBehaviorHandler(void *brain);
extern void Nav_ResetPlayerState(s32 *state);
extern s32 Nav_CollectEnemyTargets(AiController *brain);
extern s32 Target_UpdateTargetSelection(void *brain);
extern void Nav_SelectAvailableWeapon(AiController *brain, s32 *ammo);
extern s32 UpdateCloseAttack(void *brain);
extern void Nav_InitRangedCombat(SharedPlayer *player);
extern void Nav_InitCloseCombat(SharedPlayer *player);
extern void Nav_UpdatePursuitStrafe(SharedPlayer *player);
extern void Nav_UpdateRoamingWithJumps(SharedPlayer *player);
extern void Scaled_HandlePlayerTimeout(AiController *brain);

enum { ROAM = 2, PURSUE = 3, RETREAT = 7, COLLECT = 8, CARRY = 10, TAGGED = 11, JUMP = 0x10 };

static s32 decide(int state) {
    bot_brains[0].state = state;
    Nav_SelectPlayerState(&bot_brains[0]);
    return bot_brains[0].state;
}

static void test_states(int fill) {
    Bot_WorldInit(fill, 2, 1);
    Test_Check(decide(ROAM) == ROAM, "a healthy bot without a target keeps roaming");
    bot_brains[0].target = &bot_players[1];
    Test_Check(decide(ROAM) == 1, "a target starts the chase");
    bot_brains[0].target = 0;
    Test_Check(decide(PURSUE) == ROAM, "a lost target ends the attack");

    bot_players[0].health = 5 * 256;
    Test_Check(decide(ROAM) == COLLECT && bot_brains[0].routeState == 1,
               "a hurt bot goes for health");
    bot_players[0].health = BOT_ALIVE;
    Test_Check(decide(COLLECT) == ROAM, "a healed and armed bot roams again");

    for (int i = 0; i < AMMO_CLASS_COUNT; ++i)
        bot_players[0].ammo[i] = 1;
    Test_Check(decide(ROAM) == COLLECT, "a bot out of ammunition goes for more");

    Bot_WorldInit(fill, 2, 1);
    Test_Roles(ROLES_CAPTURE_THE_FLAG);
    bot_records[0].assigned = 1;
    Test_Check(decide(ROAM) == CARRY, "the marker carrier runs it home");

    Bot_WorldInit(fill, 2, 1);
    Test_Roles(ROLES_FRAG_TAG);
    G_MonkeyMark(&bot_records[0]);
    Test_Check(decide(ROAM) == TAGGED, "the tagged bot acts as tagged");
    g_gameSettings.counters.m_FragTagFlipTimer = 10;
    Test_Check(decide(PURSUE) == ROAM, "and roams while the tag flips");
}

static void test_retreat(int fill) {
    Bot_WorldInit(fill, 2, 1);
    Bot_SetPosition(0, 0.0f, 0.0f);
    Bot_SetPosition(1, 100.0f, 0.0f);
    AiController *brain = &bot_brains[0];
    brain->state = PURSUE;
    brain->handlerIndex = 0;
    brain->target = &bot_players[1];
    Nav_UpdatePursuitStrafe(&bot_players[0]);
    Test_Check(brain->visible == 1 && brain->state == RETREAT && brain->combat == 3,
               "a bot backs off a near target");
}

static void test_weapons(int fill) {
    s32 eligible[8] = {1, 1, 1, 1, 0, 0, 0, 0};
    s32 none[8] = {0};
    bool changed = false, kept = false;

    Bot_WorldInit(fill, 2, 5);
    AiController *brain = &bot_brains[0];
    bot_records[0].team = 2; /* the hardest bot takes every weapon it carries */
    bot_players[0].selectedWeapon = 6;
    bot_players[0].requestedWeapon = -1;
    Nav_SelectAvailableWeapon(brain, none);
    Test_Check(bot_players[0].requestedWeapon == -1, "nothing eligible, nothing requested");
    for (int i = 0; i < 100; ++i) {
        bot_players[0].requestedWeapon = -1;
        brain->actionDelay = 30;
        Nav_SelectAvailableWeapon(brain, eligible);
        const s32 pick = bot_players[0].requestedWeapon;
        if (pick == -1) {
            kept = true;
            Test_Check(brain->actionDelay == 30, "a kept weapon keeps its cooldown");
        } else {
            Test_Check(pick >= 6 && pick <= 9, "the pick is a carried weapon");
            Test_Check(brain->actionDelay == (pick == 6 ? 30 : 0),
                       "only a switch clears the cooldown");
            changed = changed || pick != 6;
        }
    }
    Test_Check(changed && kept, "a held weapon is usually kept and sometimes swapped");
    bot_records[0].team = 0;
    for (int i = 0; i < 100; ++i) {
        bot_players[0].requestedWeapon = -1;
        Nav_SelectAvailableWeapon(brain, eligible);
        Test_Check(bot_players[0].requestedWeapon != 6,
                   "the easiest bot takes weapon five where it carries six");
    }
    bot_players[0].computerControlled = 0;
    bot_players[0].requestedWeapon = -1;
    Nav_SelectAvailableWeapon(brain, eligible);
    Test_Check(bot_players[0].requestedWeapon == -1, "a human is left alone");
}

static void test_attack_weights(int fill) {
    static const struct {
        f32 first, second, third;
        s32 combat;
    } cases[] = {{1, 0, 0, 5}, {0, 1, 0, 4}, {0, 0, 1, 3}, {0, 0, 0, 3}};
    Bot_WorldInit(fill, 2, 2);
    AiController *brain = &bot_brains[0];
    f32 *weights = (f32 *)(Bot_Definition(0) + 0x40);
    UpdateCloseAttack(brain);
    Test_Check(brain->combat == 0, "no target, no attack");
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        weights[0] = cases[i].first;
        weights[1] = cases[i].second;
        weights[2] = cases[i].third;
        brain->target = &bot_players[1];
        brain->state = ROAM;
        UpdateCloseAttack(brain);
        Test_Check(brain->combat == cases[i].combat && brain->state == cases[i].combat,
                   "the weights pick the attack");
    }
}

static void test_timers(int fill) {
    Bot_WorldInit(fill, 2, 4);
    AiController *brain = &bot_brains[0];
    for (int i = 0; i < 50; ++i) {
        brain->jumpTimer = brain->frames = 7;
        Nav_InitRangedCombat(&bot_players[0]);
        Test_Check(brain->timer >= 12 && brain->timer <= 15 && brain->distance2E0 >= 360000 &&
                       brain->distance2E0 < 610000 && brain->jumpTimer == -1 && brain->frames == 0,
                   "ranged combat starts its timers");
        Nav_InitCloseCombat(&bot_players[0]);
        Test_Check(brain->timer >= 2 && brain->timer <= 5 && brain->distance2E0 >= 10000 &&
                       brain->distance2E0 < 42400,
                   "close combat starts shorter ones");
    }

    brain->state = ROAM;
    brain->jumpTimer = 2;
    brain->goal = brain->current + 1;
    Nav_UpdateRoamingWithJumps(&bot_players[0]);
    Test_Check(brain->jumpTimer == 1 && !((u32)bot_players[0].actionFlags & (u32)JUMP),
               "the jump waits for its timer");
    Nav_UpdateRoamingWithJumps(&bot_players[0]);
    Test_Check(brain->jumpTimer == 0 && ((u32)bot_players[0].actionFlags & (u32)JUMP),
               "then the bot jumps");
    Nav_UpdateRoamingWithJumps(&bot_players[0]);
    Test_Check(brain->jumpTimer >= 45 && brain->jumpTimer <= 135 && brain->jumpTimer % 15 == 0,
               "and rolls the next");
}

/* Every field a respawn must set, so nothing of the last life or of a dirty heap decides the next
 * one. */
#define FIELD(name) {offsetof(AiController, name), sizeof(((AiController *)0)->name), #name}
static const struct {
    size_t offset, size;
    const char *name;
} reset_fields[] = {
    FIELD(current),
    FIELD(previous),
    FIELD(fallback),
    FIELD(routeGoal),
    FIELD(destination),
    FIELD(queue),
    FIELD(candidateCount),
    FIELD(candidates),
    FIELD(target),
    FIELD(routeObject),
    FIELD(candidateAccepted),
    FIELD(candidateDistances),
    FIELD(routeState),
    FIELD(node1BC),
    FIELD(value1C8),
    FIELD(wheelProbeFrame),
    FIELD(reach),
    FIELD(clearance),
    FIELD(length),
    FIELD(state),
    FIELD(handlerIndex),
    FIELD(patrolRoute),
    FIELD(patrolRoutePosition),
    FIELD(arrived),
    FIELD(fireRequested),
    FIELD(actionFlagFrames),
    FIELD(aim),
    FIELD(speed),
    FIELD(targetPosition),
    FIELD(wheelProbeReady),
    FIELD(preferred),
    FIELD(timer),
    FIELD(pattern),
    FIELD(distance2E0),
    FIELD(actionDelay),
    FIELD(actionDuration),
    FIELD(alternateCountdown),
    FIELD(behaviorStateWordA),
    FIELD(behaviorStateWordB),
    FIELD(behaviorResetFlag),
    FIELD(routeComplete),
    FIELD(airPitchNode),
    FIELD(jumpLinkActive),
    FIELD(kindFourLinkActive),
    FIELD(holdMovement),
    FIELD(frames),
    FIELD(visible),
    FIELD(jumpTimer),
    FIELD(attackedSeconds),
    FIELD(thinkSeconds),
    FIELD(lastAttacker),
    FIELD(previousPortalLink),
    FIELD(askedLift),
    FIELD(askedStrafe),
    FIELD(steppedAside),
};

static void test_respawn(void) {
    static AiController first;
    for (int i = 0; i < 2; ++i) {
        AiController *brain = &bot_brains[0];
        Bot_WorldInit(BOT_FILL_A, 1, 6);
        memset(brain, i ? BOT_FILL_B : BOT_FILL_A, sizeof *brain);
        brain->player = &bot_players[0];
        brain->goal = 0;
        Nav_ResetPlayerState((s32 *)brain);
        if (!i)
            first = *brain;
    }
    for (size_t i = 0; i < sizeof reset_fields / sizeof *reset_fields; ++i)
        Test_Check(memcmp((const u8 *)&first + reset_fields[i].offset,
                          (const u8 *)&bot_brains[0] + reset_fields[i].offset,
                          reset_fields[i].size) == 0,
                   reset_fields[i].name);

    SharedPlayer *player = &bot_players[0];
    player->lapTimer = 30;
    Scaled_HandlePlayerTimeout(&bot_brains[0]);
    Test_Check(bot_places == 0 && player->lapTimer == 30, "a downed bot waits thirty ticks");
    player->lapTimer = 31;
    Scaled_HandlePlayerTimeout(&bot_brains[0]);
    Test_Check(bot_places == 1 && bot_placed == player && player->lapTimer == 0,
               "then it respawns once");
    g_gameSettings.counters.enabled = 1;
    bot_records[0].controlMode = 1;
    bot_records[0].character = 12;
    player->lapTimer = 900;
    Scaled_HandlePlayerTimeout(&bot_brains[0]);
    Test_Check(bot_places == 1, "a boss waits longer");
    player->lapTimer = 901;
    Scaled_HandlePlayerTimeout(&bot_brains[0]);
    Test_Check(bot_places == 2, "and then respawns");
}

/* The states the bots of the last match passed through, one bit each. */
static u32 visited;

static u32 state_bit(int state) {
    return 1U << (unsigned)state;
}

/* The decision loop of eight bots: each tick every bot runs one handler of its state and that
 * state's frame update, while health, ammunition and the bots themselves change around it. */
static BotDigest match(int fill, int hz, uint64_t seed) {
    BotDigest digest = Bot_DigestStart();
    Bot_WorldInit(fill, BOT_SEATS, seed);
    for (int i = 0; i < BOT_SEATS; ++i) {
        bot_records[i].team = (u8)(i % 3);
        f32 *weights = (f32 *)(Bot_Definition(i) + 0x40);
        weights[0] = weights[1] = weights[2] = 1.0f;
    }
    g_frameElapsedTime = 60.0f / (f32)hz;
    visited = 0;
    /* Capped to keep the test short, and still a different count at every rate. */
    const int ticks = hz < 64 ? hz : 64 + hz / 50;
    for (int tick = 0; tick < ticks; ++tick) {
        const int hurt = Graphu64_NextRandom() % BOT_SEATS;
        bot_players[hurt].health = (Graphu64_NextRandom() % BOT_HEALTH + 1) * 256;
        bot_players[hurt].ammo[2] = (s16)(Graphu64_NextRandom() % 101);
        bot_wall_x = tick % 16 < 8 ? 300.0f : (f32)BOT_NO_WALL;
        for (int bot = 0; bot < BOT_SEATS; ++bot) {
            AiController *brain = &bot_brains[bot];
            SharedPlayer *player = &bot_players[bot];
            Bot_PoisonStack(fill);
            brain->previous = brain->current;
            brain->current =
                Portal_FindNearestPointIndex(&g_navigationGraph, &player->actor.position0);
            player->actionFlags = 0;
            Nav_RunBehaviorHandler(brain);
            brain->behaviour->update(player);
            visited |= state_bit(brain->state);
            if (brain->queue[0] >= 0 && (tick + bot) % 8 == 0)
                player->actor.position0 = Bot_NodePosition(brain->queue[0]);
            Bot_DigestBrain(&digest, bot);
        }
    }
    return digest;
}

int main(void) {
    static const int fills[] = {BOT_FILL_A, BOT_FILL_B};
    for (int i = 0; i < 2; ++i) {
        test_states(fills[i]);
        test_retreat(fills[i]);
        test_weapons(fills[i]);
        test_attack_weights(fills[i]);
        test_timers(fills[i]);
    }
    test_respawn();
    Bot_Matrix("bot_det_tactics", match);
    match(BOT_FILL_A, 144, 1);
    printf("states visited: %04x\n", visited);
    Test_Check((visited & state_bit(1)) && (visited & state_bit(ROAM)) &&
                   (visited & state_bit(COLLECT)) &&
                   (visited & (state_bit(PURSUE) | state_bit(PURSUE + 1) | state_bit(PURSUE + 2))),
               "the loop chases, roams, collects and attacks");
    return 0;
}
