/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The steps of a boss fight. Time runs in seconds and places are game units. */
#include "trials/boss_fight.h"

#include <math.h>
#include <string.h>

#include "motech/status.h"

static constexpr float PI = 3.14159265f;
static constexpr float SMALLEST = 0.0001f;
/** The seconds a new phase waits before its first attack, so the player sees the change. */
static constexpr float PHASE_REST = 1.0f;

static_assert(BOSS_WEAK_MOST <= 32 && BOSS_ATTACKS_MOST <= 32, "a set of them is one bit each of 32");

/**
 * Tells whether a set holds an entry.
 * @param set The set, one bit for each entry.
 * @param bit The entry.
 * @return True when it does.
 */
static bool in(uint32_t set, int bit) {
    return (set >> (unsigned)bit & 1u) != 0;
}

/**
 * Gives the phase that runs.
 * @param fight The fight.
 * @return The phase.
 */
static const BossPhase *phase_of(const BossFight *fight) {
    return &fight->spec->phase[fight->phase];
}

/**
 * Copies a point.
 * @param out Receives the point.
 * @param in The point.
 */
static void copy(float out[3], const float in[3]) {
    memcpy(out, in, 3 * sizeof out[0]);
}

/**
 * Measures the way between two points.
 * @param a One point.
 * @param b The other.
 * @return The distance in units.
 */
static float distance(const float a[3], const float b[3]) {
    return sqrtf((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}

/**
 * Adds an event. Its caller fills what the kind uses.
 * @param fight The fight.
 * @param kind What happens.
 * @param number The phase, weak point or attack.
 * @return The event, to fill.
 */
static BossEvent *tell(BossFight *fight, BossEventKind kind, int number) {
    /* The limit is above what one step can tell. A step that met it would lose the last events and nothing else. */
    BossEvent *event = &fight->event[fight->events < BOSS_EVENTS_MOST ? fight->events++ : BOSS_EVENTS_MOST - 1];
    *event = (BossEvent){.kind = kind, .number = number};
    return event;
}

/**
 * Asks for a burst around a place.
 * @param fight The fight.
 * @param number The attack, or BOSS_NOWHERE for a landing.
 * @param at Its middle.
 * @param radius Its radius.
 * @param damage The points at its middle.
 */
static void burst(BossFight *fight, int number, const float at[3], float radius, float damage) {
    BossEvent *event = tell(fight, BOSS_EVENT_BURST, number);
    copy(event->at, at);
    event->radius = radius;
    event->damage = damage;
}

/**
 * Draws a number from 0 to count - 1.
 * @param fight The fight.
 * @param count The number of choices.
 * @return The choice, from 0.
 */
static int draw(BossFight *fight, int count) {
    uint32_t out = 0;
    return count > 0 && motech_rng_range_u32(&fight->random, 0, (uint32_t)count, &out) == MOTECH_OK ? (int)out : 0;
}

/**
 * Turns a place on the body into one of the arena.
 * @param fight The fight.
 * @param local The place on the body.
 * @param out Receives the place in the arena.
 */
void BossFight_Place(const BossFight *fight, const float local[3], float out[3]) {
    const float s = sinf(fight->at.yaw), c = cosf(fight->at.yaw);
    out[0] = fight->at.position[0] + c * local[0] - s * local[2];
    out[1] = fight->at.position[1] + local[1];
    out[2] = fight->at.position[2] - s * local[0] - c * local[2];
}

/**
 * Finds the nearest enemy, or BOSS_NOWHERE.
 * @param fight The fight.
 * @param sight What the fight sees.
 * @return Its place in the sight, or BOSS_NOWHERE.
 */
static int nearest(const BossFight *fight, const BossSight *sight) {
    int best = BOSS_NOWHERE;
    float least = INFINITY;
    for (int i = 0; i < sight->enemies && i < BOSS_ENEMIES_MOST; ++i) {
        const float away = distance(sight->floor[i], fight->at.position);
        if (away < least) {
            least = away;
            best = i;
        }
    }
    return best;
}

/**
 * Turns the way to look by at most a step, the short way round.
 * @param fight The fight.
 * @param target The place aimed at.
 * @param most The greatest turn in radians.
 */
static void turn_to(BossFight *fight, const float target[3], float most) {
    const float x = target[0] - fight->at.position[0], z = target[2] - fight->at.position[2];
    if (x * x + z * z < SMALLEST)
        return;
    const float off = remainderf(atan2f(-x, -z) - fight->at.yaw, 2.0f * PI);
    fight->at.yaw = remainderf(fight->at.yaw + fminf(fmaxf(off, -most), most), 2.0f * PI);
}

/* ---- phases and stuns ---- */

/**
 * Begins a phase.
 * @param fight The fight.
 * @param phase The phase.
 */
static void enter_phase(BossFight *fight, int phase) {
    fight->phase = phase;
    fight->stage = BOSS_REST;
    fight->clock = PHASE_REST;
    fight->mark = 0;
    fight->move_clock = phase_of(fight)->move.every;
    fight->leaping = false;
    (void)tell(fight, BOSS_EVENT_PHASE, phase);
}

/**
 * Tells whether the phase that runs is over.
 * @param fight The fight.
 * @param health The points the boss has.
 * @return True when it is.
 */
static bool phase_over(const BossFight *fight, float health) {
    const BossPhase *phase = phase_of(fight);
    if (fight->phase == fight->spec->phase_count - 1)
        return false;
    if (phase->until_broken != 0)
        return (fight->broken & phase->until_broken) == phase->until_broken;
    return health <= phase->until_health * fight->spec->health;
}

/**
 * Runs the stun down. At its end the weak points that mend are whole again.
 * @param fight The fight.
 * @param seconds The time of the step.
 */
static void step_stun(BossFight *fight, float seconds) {
    fight->stun -= seconds;
    if (fight->stun > 0.0f)
        return;
    fight->stun = 0.0f;
    for (int i = 0; i < fight->spec->weak_count; ++i) {
        if (in(fight->broken, i) && fight->spec->weak[i].mends) {
            fight->broken &= ~(1u << (unsigned)i);
            fight->weak_health[i] = fight->spec->weak[i].health;
        }
    }
    fight->stage = BOSS_REST;
    fight->clock = PHASE_REST;
    (void)tell(fight, BOSS_EVENT_WAKE, 0);
}

/* ---- moves ---- */

/**
 * Moves toward a mark and takes the next one from there, for all the way that the time allows.
 * @param fight The fight.
 * @param move How the boss moves.
 * @param seconds The time of the step.
 */
static void step_path(BossFight *fight, const BossMove *move, float seconds) {
    float way = move->speed * seconds;
    for (int i = 0; i <= move->marks && way > 0.0f; ++i) {
        const float *mark = move->mark[fight->mark];
        const float left = distance(mark, fight->at.position);
        if (left > way) {
            for (int k = 0; k < 3; ++k)
                fight->at.position[k] += (mark[k] - fight->at.position[k]) * way / left;
            return;
        }
        copy(fight->at.position, mark);
        fight->mark = (fight->mark + 1) % move->marks;
        way -= left;
    }
}

/**
 * Puts the boss on another mark when its time has come.
 * @param fight The fight.
 * @param move How the boss moves.
 * @param seconds The time of the step.
 */
static void step_teleport(BossFight *fight, const BossMove *move, float seconds) {
    fight->move_clock -= seconds;
    if (fight->move_clock > 0.0f)
        return;
    fight->move_clock += move->every;
    /* Any mark but the one it stands on. */
    fight->mark = (fight->mark + 1 + draw(fight, move->marks - 1)) % move->marks;
    copy(fight->at.position, move->mark[fight->mark]);
    copy(tell(fight, BOSS_EVENT_JUMP, fight->mark)->at, fight->at.position);
}

/**
 * Leaps to where the nearest enemy stood at the start of the leap, over an arc, and strikes the ground there.
 * @param fight The fight.
 * @param sight What the fight sees.
 * @param move How the boss moves.
 * @param seconds The time of the step.
 */
static void step_leap(BossFight *fight, const BossSight *sight, const BossMove *move, float seconds) {
    if (!fight->leaping) {
        fight->move_clock -= seconds;
        const int target = nearest(fight, sight);
        if (fight->move_clock > 0.0f || target == BOSS_NOWHERE)
            return;
        fight->leaping = true;
        fight->leap = 0.0f;
        copy(fight->leap_from, fight->at.position);
        copy(fight->leap_to, sight->floor[target]);
        fight->leap_time = fmaxf(distance(fight->leap_from, fight->leap_to) / move->speed, SMALLEST);
        return;
    }
    fight->leap += seconds;
    const float share = fminf(fight->leap / fight->leap_time, 1.0f);
    for (int i = 0; i < 3; ++i)
        fight->at.position[i] = fight->leap_from[i] + (fight->leap_to[i] - fight->leap_from[i]) * share;
    fight->at.position[1] += move->height * 4.0f * share * (1.0f - share);
    if (share < 1.0f)
        return;
    fight->leaping = false;
    fight->move_clock = move->every;
    burst(fight, BOSS_NOWHERE, fight->at.position, move->radius, move->damage);
}

/**
 * Moves the boss as its phase says.
 * @param fight The fight.
 * @param sight What the fight sees.
 * @param seconds The time of the step.
 */
static void step_move(BossFight *fight, const BossSight *sight, float seconds) {
    const BossMove *move = &phase_of(fight)->move;
    if (move->kind == BOSS_HUNT)
        return;
    const int target = nearest(fight, sight);
    if (target != BOSS_NOWHERE)
        turn_to(fight, sight->floor[target], move->turn * seconds);
    if (move->kind == BOSS_PATH)
        step_path(fight, move, seconds);
    else if (move->kind == BOSS_TELEPORT)
        step_teleport(fight, move, seconds);
    else if (move->kind == BOSS_LEAP)
        step_leap(fight, sight, move, seconds);
}

/* ---- attacks ---- */

/**
 * Picks an attack of the phase, another than the last one when it has two or more.
 * @param fight The fight.
 * @return The attack, or BOSS_NOWHERE.
 */
static int pick_attack(BossFight *fight) {
    const uint32_t set = phase_of(fight)->attacks;
    int choice[BOSS_ATTACKS_MOST];
    int count = 0;
    for (int i = 0; i < fight->spec->attack_count; ++i) {
        const bool allowed = i != fight->attack || set == 1u << (unsigned)i;
        if (in(set, i) && allowed)
            choice[count++] = i;
    }
    return count ? choice[draw(fight, count)] : BOSS_NOWHERE;
}

/**
 * Fixes the way of a shot from the muzzle to an enemy.
 * @param fight The fight.
 * @param attack The attack.
 * @param target The place aimed at.
 */
static void aim_shot(BossFight *fight, const BossAttack *attack, const float target[3]) {
    float from[3];
    BossFight_Place(fight, attack->from, from);
    const float length = fmaxf(distance(target, from), SMALLEST);
    for (int i = 0; i < 3; ++i)
        fight->aim[i] = (target[i] - from[i]) / length;
}

/**
 * Strikes once. The strikes of a shot fan out from one side of its spread to the other.
 * @param fight The fight.
 * @param attack The attack.
 */
static void strike(BossFight *fight, const BossAttack *attack) {
    if (attack->kind == BOSS_BURST) {
        burst(fight, fight->attack, attack->on_target ? fight->aim : fight->at.position, attack->radius, attack->damage);
        return;
    }
    const float share = attack->count > 1 ? (float)fight->struck / (float)(attack->count - 1) - 0.5f : 0.0f;
    const float s = sinf(attack->spread * share), c = cosf(attack->spread * share);
    BossEvent *event = tell(fight, BOSS_EVENT_SHOT, fight->attack);
    BossFight_Place(fight, attack->from, event->at);
    event->way[0] = c * fight->aim[0] + s * fight->aim[2];
    event->way[1] = fight->aim[1];
    event->way[2] = c * fight->aim[2] - s * fight->aim[0];
}

/**
 * Runs the attack through its rest, its warning and its strikes. Time left over from one goes to the next.
 * @param fight The fight.
 * @param sight What the fight sees.
 * @param seconds The time of the step.
 */
static void step_attack(BossFight *fight, const BossSight *sight, float seconds) {
    fight->clock -= seconds;
    while (fight->clock <= 0.0f) {
        const int target = nearest(fight, sight);
        if (fight->stage == BOSS_REST) {
            const int next = target == BOSS_NOWHERE ? BOSS_NOWHERE : pick_attack(fight);
            if (next == BOSS_NOWHERE) {
                fight->clock = 0.0f; /* it waits for an enemy or for a phase with an attack */
                return;
            }
            fight->attack = next;
            fight->stage = BOSS_WARN;
            fight->struck = 0;
            fight->clock += fight->spec->attack[next].warn;
            copy(fight->aim, sight->floor[target]); /* a burst strikes the place the warning began for */
            (void)tell(fight, BOSS_EVENT_WARN, next);
            continue;
        }
        const BossAttack *attack = &fight->spec->attack[fight->attack];
        if (fight->stage == BOSS_WARN) {
            fight->stage = BOSS_STRIKE;
            if (attack->kind == BOSS_SHOT) {
                if (target == BOSS_NOWHERE) {
                    fight->stage = BOSS_REST; /* its enemy fell during the warning */
                    fight->clock = attack->rest;
                    return;
                }
                aim_shot(fight, attack, sight->enemy[target]);
            }
        }
        strike(fight, attack);
        const bool done = ++fight->struck >= attack->count;
        fight->clock += done ? attack->rest : attack->gap;
        if (done) {
            fight->stage = BOSS_REST;
            return; /* one attack a step at most, which bounds the events */
        }
    }
}

/* ---- the fight ---- */

/**
 * Begins a fight. boss_fight.h says more.
 * @param fight The fight.
 * @param spec The boss.
 * @param seed The seed of its draws.
 */
void BossFight_Start(BossFight *fight, const BossSpec *spec, uint64_t seed) {
    *fight = (BossFight){.spec = spec, .at = spec->start, .attack = BOSS_NOWHERE};
    motech_rng_seed(&fight->random, seed, motech_rng_key("monkeywars.boss"));
    for (int i = 0; i < spec->weak_count; ++i)
        fight->weak_health[i] = spec->weak[i].health;
    enter_phase(fight, 0);
    fight->events = 0; /* the start of the match tells of the first phase */
}

/**
 * Tells whether the bot plays the body.
 * @param fight The fight.
 * @return True in a hunt.
 */
bool BossFight_Hunts(const BossFight *fight) {
    return fight->stun == 0.0f && phase_of(fight)->move.kind == BOSS_HUNT;
}

/**
 * Tells whether the fight moves the body.
 * @param fight The fight.
 * @return True when it does.
 */
bool BossFight_Drives(const BossFight *fight) {
    return phase_of(fight)->move.kind != BOSS_HUNT;
}

/**
 * Runs the fight for one step.
 * @param fight The fight.
 * @param sight What the fight sees.
 * @param seconds The time of the step.
 */
void BossFight_Step(BossFight *fight, const BossSight *sight, float seconds) {
    const uint32_t broken = fight->broken;
    fight->events = 0;
    if (sight->health <= 0.0f)
        return;
    if (!BossFight_Drives(fight))
        fight->at = sight->at;
    /* What broke since the last step. BossFight_Hit began the stun. */
    for (int i = 0; i < fight->spec->weak_count; ++i)
        if (in(broken, i) && fight->weak_health[i] <= 0.0f) {
            fight->weak_health[i] = INFINITY; /* it is told once */
            (void)tell(fight, BOSS_EVENT_BROKEN, i);
            if (fight->spec->weak[i].stun > 0.0f)
                (void)tell(fight, BOSS_EVENT_STUN, i);
        }
    /* A leap lands first, or the next phase would begin in the air. */
    while (!fight->leaping && phase_over(fight, sight->health))
        enter_phase(fight, fight->phase + 1);
    if (fight->stun > 0.0f) {
        step_stun(fight, seconds);
        return;
    }
    step_move(fight, sight, seconds);
    if (!fight->leaping)
        step_attack(fight, sight, seconds);
}

/**
 * Finds the weak point a hit meets.
 * @param fight The fight.
 * @param place Its place in the order of the names.
 * @param way The way of the hit.
 * @return The weak point, or BOSS_NOWHERE.
 */
int BossFight_Aim(const BossFight *fight, const float place[3], const float way[3]) {
    static const float still[3] = {0};
    const float length = distance(way, still);
    const uint32_t open = phase_of(fight)->weak & ~fight->broken;
    int best = BOSS_NOWHERE;
    float least = INFINITY;
    for (int i = 0; i < fight->spec->weak_count; ++i) {
        const BossWeakPoint *weak = &fight->spec->weak[i];
        if (!in(open, i))
            continue;
        float middle[3], along = 0.0f;
        BossFight_Place(fight, weak->at, middle);
        for (int k = 0; k < 3 && length > SMALLEST; ++k)
            along += (middle[k] - place[k]) * way[k] / length;
        /* A shot goes no deeper than the middle of the hull, so a weak point at the back is safe from the front. */
        along = fminf(fmaxf(along, 0.0f), fight->spec->radius + weak->radius);
        float reached[3];
        for (int k = 0; k < 3; ++k)
            reached[k] = place[k] + (length > SMALLEST ? way[k] / length * along : 0.0f);
        if (distance(reached, middle) <= weak->radius && along < least) {
            least = along;
            best = i;
        }
    }
    return best;
}

/**
 * Counts a hit.
 * @param fight The fight.
 * @param weak The weak point it met, or BOSS_NOWHERE.
 * @param damage The points of the hit.
 * @return The points that count.
 */
float BossFight_Hit(BossFight *fight, int weak, float damage) {
    if (weak == BOSS_NOWHERE)
        return damage * (fight->stun > 0.0f ? 1.0f : phase_of(fight)->body);
    const BossWeakPoint *point = &fight->spec->weak[weak];
    if (point->health > 0.0f && !in(fight->broken, weak)) {
        fight->weak_health[weak] -= damage;
        if (fight->weak_health[weak] <= 0.0f) {
            fight->broken |= 1u << (unsigned)weak;
            fight->stun = fmaxf(fight->stun, point->stun);
        }
    }
    return damage * point->scale;
}
