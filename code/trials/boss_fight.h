/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fight against one pack boss: its phases, weak points, stuns, moves and attacks.
 *
 * It is plain data and pure steps. It draws nothing, spawns nothing and knows no record of the game. Equal seeds, sights and
 * steps give equal fights. Each step answers with what the game carries out now.
 *
 * The game keeps the health of the boss, because its own rules hurt, heal and kill. The fight reads it in each step.
 */
#ifndef BOSS_FIGHT_H
#define BOSS_FIGHT_H

#include <stdint.h>

#include "motech/rng.h"
#include "trials/boss_spec.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    BOSS_ENEMIES_MOST = 16,
    BOSS_EVENTS_MOST = 80, /* more than the strikes of one attack and what a step adds to them */
    BOSS_NOWHERE = -1
};

/** What the game sees before a step. */
typedef struct BossSight {
    float health; /* points left */
    BossPlace at; /* where the body stands, which the fight takes over from a hunt */
    int enemies;  /* those that stand. With none the boss holds its fire */
    float enemy[BOSS_ENEMIES_MOST][3]; /* the middle of each body */
    float floor[BOSS_ENEMIES_MOST][3]; /* the feet of each */
} BossSight;

typedef enum BossEventKind {
    BOSS_EVENT_PHASE,  /* number is the phase that began */
    BOSS_EVENT_BROKEN, /* number is the weak point that broke */
    BOSS_EVENT_STUN,
    BOSS_EVENT_WAKE,
    BOSS_EVENT_WARN,   /* number is the attack that is about to strike */
    BOSS_EVENT_SHOT,   /* number is the attack. at and way say where its weapon fires */
    BOSS_EVENT_BURST,  /* everything within radius of at takes up to damage points */
    BOSS_EVENT_JUMP    /* the boss stands somewhere else at once */
} BossEventKind;

typedef struct BossEvent {
    BossEventKind kind;
    int number;
    float at[3], way[3]; /* way has length 1 */
    float radius, damage;
} BossEvent;

typedef enum BossStage { BOSS_REST, BOSS_WARN, BOSS_STRIKE } BossStage;

typedef struct BossFight {
    const BossSpec *spec;
    MoTechRng random;
    int phase;
    BossPlace at;
    float weak_health[BOSS_WEAK_MOST];
    uint32_t broken;     /* one bit for each weak point that is broken now */
    float stun;          /* seconds left of it */
    BossStage stage;
    int attack;          /* the one that is warned of or strikes, BOSS_NOWHERE before the first */
    int struck;          /* its strikes so far */
    float clock;         /* seconds until the next thing the stage does */
    float aim[3];        /* the way of a shot or the place of a burst, fixed as the warning ends or begins */
    int mark;            /* path and teleport: the one it goes to or stands on */
    float move_clock;    /* teleport and leap: seconds until the next */
    bool leaping;
    float leap, leap_time; /* seconds in the air and the whole of the flight */
    float leap_from[3], leap_to[3];
    int events;
    BossEvent event[BOSS_EVENTS_MOST];
} BossFight;

/**
 * Starts a fight in the first phase, whole and at the start of the boss.
 * @param spec The boss, which has to outlive the fight.
 * @param seed The seed of the match.
 */
void BossFight_Start(BossFight *fight, const BossSpec *spec, uint64_t seed);

/**
 * Runs the fight for some time.
 * @param sight What the game sees now.
 * @param seconds The time of the frame, at least 0.
 * @behavior Leaves the events of this step in event[0] to event[events - 1], in order. A boss without health does nothing.
 */
void BossFight_Step(BossFight *fight, const BossSight *sight, float seconds);

/** Tells whether the fight places the body. In a hunt the bot of the game does, unless the boss is stunned. */
bool BossFight_Drives(const BossFight *fight);

/** Tells whether the bot of the game may move and fire the body now. */
bool BossFight_Hunts(const BossFight *fight);

/**
 * Finds the weak point that a shot means.
 * @param place Where it met the hull.
 * @param way Where it was going, of any length. Zero for a hit without a way, which has to lie in the weak point itself.
 * @return The open weak point that the line reaches first, no deeper than the middle of the hull, or BOSS_NOWHERE.
 */
int BossFight_Aim(const BossFight *fight, const float place[3], const float way[3]);

/**
 * Takes a hit.
 * @param weak The weak point of BossFight_Aim, or BOSS_NOWHERE for the body.
 * @param damage The points of the hit.
 * @return The points that count against the health of the boss.
 * @behavior A weak point that breaks stuns the boss in the next step.
 */
float BossFight_Hit(BossFight *fight, int weak, float damage);

/**
 * Gives the place of a point of the body.
 * @param local To the right of the boss, up and to its front.
 * @param out Receives the place in the arena.
 */
void BossFight_Place(const BossFight *fight, const float local[3], float out[3]);

#ifdef __cplusplus
}
#endif

#endif
