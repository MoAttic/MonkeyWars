/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The step from alive to dead, and who a hit is credited to: friendly fire, self damage, bot
 * difficulty, the world. */
#include "harness.h"
#include "match_roles.h"

static void zero_threshold(void) {
    Harness_Reset(0);
    Harness_Hit(VICTIM, FULL_HEALTH - 1, 0, -1);
    Test_Check(g_players[VICTIM].health == 1 && g_log.deaths == 0,
               "one unit of health is still alive");
    Harness_Hit(VICTIM, 1, 0, -1);
    Test_Check(g_players[VICTIM].health == 0 && g_log.deaths == 1, "exactly zero health is death");
    Test_Check(g_log.states == 1 && g_log.last_state == 22, "an ordinary death enters state 22");
    Test_Check(g_players[VICTIM].roundResetWordB == 0, "an exact kill is no overkill");

    const int sounds = g_log.hit_sounds;
    const int flashes = g_log.flashes;
    Harness_Hit(VICTIM, LETHAL_HIT, 0, -1);
    Test_Check(g_players[VICTIM].health == 0 && g_log.deaths == 1 && g_log.states == 1,
               "a dead player does not die twice");
    Test_Check(g_log.hit_sounds == sounds && g_log.flashes == flashes,
               "a dead player raises no hit feedback");
}

static void overkill(void) {
    Harness_Reset(0);
    g_players[VICTIM].health = POINT;
    Harness_Hit(VICTIM, POINT + 7679, 0, -1);
    Test_Check(g_players[VICTIM].health == 0 && g_players[VICTIM].roundResetWordB == 0,
               "just under thirty points past zero leaves the body whole");
    Harness_Reset(0);
    g_players[VICTIM].health = POINT;
    Harness_Hit(VICTIM, POINT + 7680, 0, -1);
    Test_Check(g_players[VICTIM].health == 0 && g_players[VICTIM].roundResetWordB == 1,
               "thirty points past zero gibs, and health clamps at zero");
}

/** The state a death by one hit enters. */
static int death_state(s16 action, s32 flags, s32 kind, s32 special) {
    Harness_Reset(0);
    g_players[VICTIM].actionState = action;
    g_players[VICTIM].specialState = special;
    Harness_Hit(VICTIM, FULL_HEALTH, flags, kind);
    Test_Check(g_log.deaths == 1, "the hit kills");
    return g_log.last_state;
}

static void death_states(void) {
    Test_Check(death_state(15, 0, -1, 0) == 33, "state 15 dies into 33");
    for (s16 action = 9; action <= 12; ++action) {
        Test_Check(death_state(action, 0, -1, 0) == 31, "states 9 to 12 die into 31");
    }
    Test_Check(death_state(STANDING, 0x1000, -1, 0) == 31, "flag 0x1000 dies into 31");
    Test_Check(death_state(STANDING, 0x200, -1, 0) == 25, "flag 0x200 dies into 25");
    Test_Check(death_state(STANDING, 0x4000, -1, 0) == 41, "flag 0x4000 dies into 41");
    Test_Check(death_state(10, 0x4000, -1, 0) == 42, "flag 0x4000 in state 10 dies into 42");
    Test_Check(death_state(STANDING, 0, -1, 1) == 30, "a hit from behind dies into 30");
    Test_Check(death_state(STANDING, 0, -1, 2) == 29, "a hit from the front dies into 29");
    Test_Check(death_state(STANDING, 0x4000, 23, 0) == 23, "a forced kind picks the death state");
}

typedef struct Sides {
    int teams, friendly_fire, bots;
    u8 victim_rank, other_rank;
} Sides;

/** Health a teammate or enemy loses to a ten point hit of the other player. */
static s32 other_hit(Sides sides) {
    Harness_Reset(0);
    g_gameSettings.counters.teams = sides.teams;
    g_gameSettings.multiplayerRuleBytes[0] = (u8)sides.friendly_fire;
    g_gameSettings.playerSettings[VICTIM].rank = sides.victim_rank;
    g_gameSettings.playerSettings[OTHER].rank = sides.other_rank;
    g_gameSettings.playerSettings[OTHER].team = 2;
    g_players[VICTIM].computerControlled = sides.bots;
    g_players[OTHER].computerControlled = sides.bots;
    Harness_Packet(VICTIM, &g_players[OTHER].actor, 10 * POINT, 0);
    return FULL_HEALTH - g_players[VICTIM].health;
}

static void friendly_fire(void) {
    const Sides mates = {.teams = 1, .victim_rank = 2, .other_rank = 2};
    Sides sides = mates;

    Test_Check(other_hit(sides) == 0, "friendly fire off spares a teammate");
    sides.friendly_fire = 1;
    Test_Check(other_hit(sides) == 10 * POINT, "friendly fire on hurts a teammate");
    sides = mates;
    sides.other_rank = 3;
    Test_Check(other_hit(sides) == 10 * POINT, "another team is always hurt");
    sides = mates;
    sides.teams = 0;
    Test_Check(other_hit(sides) == 10 * POINT, "without teams ranks spare nobody");
    sides = mates;
    sides.bots = 1;
    Test_Check(other_hit(sides) == 10 * POINT, "two bots of a team hurt each other");
}

static void self_and_difficulty(void) {
    Harness_Reset(0);
    Harness_Packet(VICTIM, &g_players[VICTIM].actor, 10 * POINT, 0);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH - 10 * POINT,
               "a player actor as its own source hits in full");

    Harness_Reset(0);
    static union {
        Shared_Particle particle;
        LevelActor actor;
    } s_shot;
    memset(&s_shot, 0, sizeof s_shot);
    LevelActor *rocket = &s_shot.actor;
    rocket->kind = 2;
    s_shot.particle.owner = (void *)&g_players[VICTIM];
    Harness_Packet(VICTIM, &s_shot.particle, 10 * POINT, 0);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH - 10 * POINT / 4,
               "a player's own shot does a quarter");

    static const struct {
        u8 difficulty;
        s32 lost;
    } s_levels[] = {{0, 1536}, {1, 2048}, {2, 2560}, {9, 1536}};
    for (int i = 0; i < 4; ++i) {
        Harness_Reset(0);
        g_players[OTHER].computerControlled = 1;
        g_gameSettings.playerSettings[OTHER].team = s_levels[i].difficulty;
        Harness_Packet(VICTIM, &g_players[OTHER].actor, 10 * POINT, 0);
        Test_Check(g_players[VICTIM].health == FULL_HEALTH - s_levels[i].lost,
                   "bot difficulty scales its hits");
    }
    Test_Check(g_gameSettings.playerSettings[OTHER].team == 0,
               "an unknown difficulty becomes the easiest");
}

static void credit(void) {
    Harness_Reset(0);
    Test_Roles(ROLES_NONE);
    Harness_Packet(VICTIM, &g_players[OTHER].actor, LETHAL_HIT, 0);
    Harness_Packet(VICTIM, &g_players[OTHER].actor, LETHAL_HIT, 0);
    Test_Check(g_gameSettings.playerSettings[OTHER].score == 1,
               "a kill is one point, however often the body is hit");
    Test_Check(g_gameSettings.playerSettings[OTHER].deathsNormal[VICTIM] == 1 &&
                   g_gameSettings.playerSettings[VICTIM].killsNormal[OTHER] == 1,
               "the kill is entered once for killer and victim");
    Test_Check(g_players[VICTIM].lastKiller == &g_players[OTHER],
               "the victim remembers the killer");
    Test_Check(g_players[OTHER].killHistory[1] == &g_players[VICTIM],
               "the killer remembers the victim");

    Harness_Reset(0);
    Test_Roles(ROLES_NONE);
    Harness_Packet(VICTIM, 0, LETHAL_HIT, 0);
    Test_Check(g_players[VICTIM].health == 0 && g_log.deaths == 1, "the world can kill");
    Test_Check((s16)g_gameSettings.playerSettings[VICTIM].score == -1 &&
                   g_gameSettings.playerSettings[VICTIM].total == 1 &&
                   g_gameSettings.playerSettings[OTHER].score == 0,
               "a death to the world is the victim's own");

    Harness_Reset(0);
    Test_Roles(ROLES_NONE);
    g_players[VICTIM].shield = 60.0f;
    Harness_Packet(VICTIM, &g_players[OTHER].actor, LETHAL_HIT, 0);
    Test_Check(g_players[VICTIM].health == FULL_HEALTH &&
                   g_gameSettings.playerSettings[OTHER].score == 0,
               "a shielded hit scores nothing");
}

void Test_Lethal(void) {
    zero_threshold();
    overkill();
    death_states();
    friendly_fire();
    self_and_difficulty();
    credit();
}
