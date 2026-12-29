/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Whole boss fights without a game: a stun cycle, a ship whose rotors break, a hunter that starts to teleport, the leap with its
 * landing, the attacks and the same fight twice from one seed. */
#include <math.h>
#include <string.h>

#include "motech/status.h"
#include "test_check.h"
#include "trials/boss_fight.h"

static const char warden[] = {
#embed "fixtures/data/fixture/bosses/warden.json"
    , '\0'};
static const char skyship[] = {
#embed "fixtures/data/fixture/bosses/skyship.json"
    , '\0'};
static const char ranger[] = {
#embed "fixtures/data/fixture/bosses/ranger.json"
    , '\0'};

static constexpr float TICK = 1.0f / 60.0f;
enum { SEED = 7 };

/** A fight with the boss it plays and what the game would see. */
typedef struct Arena {
    BossSpec *spec;
    BossFight fight;
    BossSight sight;
} Arena;

/**
 * Opens a boss against one enemy 8 metres in front of it, whose middle is 1 metre above its feet.
 * @param arena Receives the fight.
 * @param name The name of the boss.
 * @param text Its file.
 */
static void open_arena(Arena *arena, const char *name, const char *text) {
    char why[256] = "";
    memset(arena, 0, sizeof *arena);
    Test_Check(BossSpec_Read(name, text, strlen(text), &arena->spec, why, sizeof why) == MOTECH_OK, why);
    BossFight_Start(&arena->fight, arena->spec, SEED);
    arena->sight.health = arena->spec->health;
    arena->sight.at = arena->spec->start;
    arena->sight.enemies = 1;
    arena->sight.floor[0][2] = arena->sight.enemy[0][2] = 200.0f;
    arena->sight.enemy[0][1] = 92.0f;
}

/**
 * Tells whether two points are one.
 * @param a One point.
 * @param b The other.
 * @return True when they are.
 */
static bool same(const float a[3], const float b[3]) {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2];
}

/**
 * Counts the events of a kind in the last step.
 * @param arena The fight.
 * @param kind The kind of event.
 * @return Their count.
 */
static int told(const Arena *arena, BossEventKind kind) {
    int count = 0;
    for (int i = 0; i < arena->fight.events; i++) {
        count += arena->fight.event[i].kind == kind;
    }
    return count;
}

/**
 * Runs the fight and counts the events of a kind on the way.
 * @param arena The fight.
 * @param seconds How long.
 * @param kind The kind of event.
 * @return Their count.
 */
static int run(Arena *arena, float seconds, BossEventKind kind) {
    const long ticks = lroundf(seconds / TICK);
    int count = 0;
    for (long i = 0; i < ticks; i++) {
        BossFight_Step(&arena->fight, &arena->sight, TICK);
        count += told(arena, kind);
    }
    return count;
}

/**
 * Hurts the boss through the fight, as the game does.
 * @param arena The fight.
 * @param weak The weak point, or BOSS_NOWHERE.
 * @param damage The points.
 */
static void hurt(Arena *arena, int weak, float damage) {
    arena->sight.health -= BossFight_Hit(&arena->fight, weak, damage);
}

/** The guard of the warden lets nothing through until its eye breaks. Then it stands stunned, and the eye mends. */
static void stun_cycle(void) {
    Arena arena;
    open_arena(&arena, "fixture:warden", warden);
    hurt(&arena, BOSS_NOWHERE, 50.0f);
    Test_Check(arena.sight.health == 400.0f, "the guarded body takes nothing");
    hurt(&arena, 0, 39.0f);
    BossFight_Step(&arena.fight, &arena.sight, TICK);
    Test_Check(told(&arena, BOSS_EVENT_BROKEN) == 0 && arena.fight.stun == 0.0f, "the eye holds");
    hurt(&arena, 0, 1.0f);
    BossFight_Step(&arena.fight, &arena.sight, TICK);
    Test_Check(told(&arena, BOSS_EVENT_BROKEN) == 1 && told(&arena, BOSS_EVENT_STUN) == 1 && arena.fight.stun > 3.9f,
               "the last point breaks it and stuns the boss");
    const float before = arena.sight.health;
    hurt(&arena, BOSS_NOWHERE, 50.0f);
    Test_Check(arena.sight.health == before - 50.0f, "a stunned boss takes every hit whole");
    Test_Check(run(&arena, 3.9f, BOSS_EVENT_SHOT) == 0, "it does not strike in its stun");
    Test_Check(run(&arena, 0.2f, BOSS_EVENT_WAKE) == 1 && arena.fight.broken == 0 && arena.fight.weak_health[0] == 40.0f,
               "it wakes once, and its eye is whole");
    hurt(&arena, 0, 40.0f);
    Test_Check(run(&arena, TICK, BOSS_EVENT_BROKEN) >= 1, "the eye breaks again");
    BossSpec_Free(arena.spec);
}

/** Half the health turns the warden to its second phase, where it leaps onto the place its enemy stood on. */
static void leap_lands(void) {
    Arena arena;
    open_arena(&arena, "fixture:warden", warden);
    arena.sight.health = 200.0f;
    BossFight_Step(&arena.fight, &arena.sight, TICK);
    Test_Check(told(&arena, BOSS_EVENT_PHASE) == 1 && arena.fight.phase == 1, "half its health ends the first phase");
    float top = 0.0f;
    int landings = 0;
    for (int i = 0; i < 60 * 6 && landings == 0; i++) {
        BossFight_Step(&arena.fight, &arena.sight, TICK);
        top = fmaxf(top, arena.fight.at.position[1]);
        for (int e = 0; e < arena.fight.events; e++) {
            const BossEvent *event = &arena.fight.event[e];
            if (event->kind == BOSS_EVENT_BURST && event->number == BOSS_NOWHERE) {
                landings++;
                Test_Check(event->radius == 200.0f && event->damage == 30.0f && fabsf(event->at[2] - 200.0f) < 0.1f,
                           "it strikes where its enemy stood");
            }
        }
    }
    Test_Check(landings == 1 && top > 140.0f && fabsf(arena.fight.at.position[1]) < 0.1f, "it flew an arc and stands again");
    BossSpec_Free(arena.spec);
}

/** The ship ends its first phase when both rotors are gone, whatever its health is, and flies its marks at its speed. */
static void parts_break(void) {
    Arena arena;
    open_arena(&arena, "fixture:skyship", skyship);
    const float from = arena.fight.at.position[0];
    (void)run(&arena, 1.0f, BOSS_EVENT_PHASE);
    Test_Check(fabsf(arena.fight.at.position[0] - from - 500.0f) < 20.0f && arena.fight.at.position[1] == 400.0f,
               "it flies 10 metres in a second at its height");
    hurt(&arena, 0, 100.0f);
    Test_Check(run(&arena, 0.1f, BOSS_EVENT_PHASE) == 0, "one rotor is not enough");
    hurt(&arena, 1, 100.0f);
    Test_Check(run(&arena, TICK, BOSS_EVENT_PHASE) == 1 && arena.fight.phase == 1, "the second one ends the phase");
    Test_Check(run(&arena, 2.1f, BOSS_EVENT_WAKE) == 1 && (arena.fight.broken & 3U) == 3U, "its rotors stay broken");
    BossSpec_Free(arena.spec);
}

/** The hunter belongs to the bot of the game until it starts to teleport from mark to mark. */
static void hunt_then_teleport(void) {
    Arena arena;
    open_arena(&arena, "fixture:ranger", ranger);
    arena.sight.at.position[0] = 77.0f;
    BossFight_Step(&arena.fight, &arena.sight, TICK);
    Test_Check(BossFight_Hunts(&arena.fight) && !BossFight_Drives(&arena.fight) && arena.fight.at.position[0] == 77.0f,
               "the fight follows the bot");
    arena.sight.health = 150.0f;
    BossFight_Step(&arena.fight, &arena.sight, TICK);
    Test_Check(!BossFight_Hunts(&arena.fight) && BossFight_Drives(&arena.fight), "the fight takes the body over");
    float last[3];
    memcpy(last, arena.fight.at.position, sizeof last);
    int jumps = 0;
    for (int i = 0; i < 60 * 11; i++) {
        BossFight_Step(&arena.fight, &arena.sight, TICK);
        if (told(&arena, BOSS_EVENT_JUMP) != 0) {
            jumps++;
            Test_Check(!same(last, arena.fight.at.position), "every jump goes to another mark");
            memcpy(last, arena.fight.at.position, sizeof last);
        }
    }
    Test_Check(jumps == 4, "one jump each two and a half seconds");
    BossSpec_Free(arena.spec);
}

/** A shot warns, then fans its strikes around the way to the enemy. A fallen enemy ends the fire. */
static void attacks(void) {
    Arena arena;
    open_arena(&arena, "fixture:ranger", ranger);
    arena.sight.health = 100.0f;
    float warned = -1.0f, fired = -1.0f;
    for (int i = 0; i < 60 * 4 && fired < 0.0f; i++) {
        BossFight_Step(&arena.fight, &arena.sight, TICK);
        warned = warned < 0.0f && told(&arena, BOSS_EVENT_WARN) ? (float)i * TICK : warned;
        fired = told(&arena, BOSS_EVENT_SHOT) ? (float)i * TICK : fired;
    }
    Test_Check(warned > 0.9f && fabsf(fired - warned - 0.5f) < 0.02f, "a second of rest, then half a second of warning");
    Test_Check(told(&arena, BOSS_EVENT_SHOT) == 5, "five shots at once");
    const BossEvent *first = &arena.fight.event[0], *middle = &arena.fight.event[2], *last = &arena.fight.event[4];
    const float fan = acosf(first->way[0] * last->way[0] + first->way[2] * last->way[2] + first->way[1] * last->way[1]);
    Test_Check(fabsf(fan - 1.0472f) < 0.03f, "60 degrees from the first to the last");
    float met[3];
    for (int i = 0; i < 3; i++) {
        met[i] = middle->at[i] + middle->way[i] * hypotf(arena.sight.enemy[0][0] - middle->at[0],
                                                        arena.sight.enemy[0][2] - middle->at[2]);
    }
    Test_Check(hypotf(met[0] - arena.sight.enemy[0][0], met[2] - arena.sight.enemy[0][2]) < 5.0f, "the middle one meets the enemy");
    arena.sight.enemies = 0;
    Test_Check(run(&arena, 5.0f, BOSS_EVENT_SHOT) == 0, "nobody left, no fire");
    arena.sight.enemies = 1;
    arena.sight.health = 0.0f;
    Test_Check(run(&arena, 5.0f, BOSS_EVENT_SHOT) == 0, "a dead boss does nothing");
    BossSpec_Free(arena.spec);
}

/** A shot finds the weak point on its line. One at the back is safe from the front, and a shut or broken one is body. */
static void aiming(void) {
    Arena arena;
    open_arena(&arena, "fixture:warden", warden);
    /* The boss looks along +z from z -200, so its front face is at -100 and its eye at height 160. */
    const float front[3] = {0.0f, 160.0f, -100.0f}, low[3] = {0.0f, 100.0f, -100.0f}, behind[3] = {0.0f, 100.0f, -300.0f};
    const float in[3] = {0.0f, 0.0f, -40.0f}, out[3] = {0.0f, 0.0f, 40.0f}, still[3] = {0.0f, 0.0f, 0.0f};
    Test_Check(BossFight_Aim(&arena.fight, front, in) == 0 && BossFight_Aim(&arena.fight, front, still) == 0, "the eye");
    Test_Check(BossFight_Aim(&arena.fight, low, in) == BOSS_NOWHERE, "the chest is body");
    Test_Check(BossFight_Aim(&arena.fight, behind, out) == BOSS_NOWHERE, "its back is shut in the first phase");
    arena.sight.health = 200.0f;
    BossFight_Step(&arena.fight, &arena.sight, TICK);
    Test_Check(BossFight_Aim(&arena.fight, behind, out) == 1, "and open in the second");
    Test_Check(BossFight_Aim(&arena.fight, low, in) == BOSS_NOWHERE, "but not through the body");
    (void)BossFight_Hit(&arena.fight, 0, 40.0f);
    Test_Check(BossFight_Aim(&arena.fight, front, in) == BOSS_NOWHERE, "a broken eye is body");
    BossSpec_Free(arena.spec);
}

/** Equal seeds and equal steps give equal fights, step for step. */
static void same_seed_same_fight(void) {
    Arena one, two;
    open_arena(&one, "fixture:warden", warden);
    open_arena(&two, "fixture:warden", warden);
    one.sight.health = two.sight.health = 150.0f;
    for (int i = 0; i < 60 * 20; i++) {
        BossFight_Step(&one.fight, &one.sight, TICK);
        BossFight_Step(&two.fight, &two.sight, TICK);
        Test_Check(one.fight.events == two.fight.events && one.fight.attack == two.fight.attack &&
                       same(one.fight.at.position, two.fight.at.position) && one.fight.at.yaw == two.fight.at.yaw,
                   "the two fights agree");
    }
    BossSpec_Free(one.spec);
    BossSpec_Free(two.spec);
}

/**
 * Runs the fights.
 * @return 0. A failed check ends the program with its reason.
 */
int main(void) {
    stun_cycle();
    leap_lands();
    parts_break();
    hunt_then_teleport();
    attacks();
    aiming();
    same_seed_same_fight();
    return 0;
}
