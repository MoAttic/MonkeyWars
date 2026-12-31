/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_arms_trigger.c
 * @brief The hands of a pack weapon and the flight of what it throws: each trigger, the magazine, the empty store, the spread,
 * the homing turn, the bounce, the lead of a bot and the splash.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "fighter/arms_trigger.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                  \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

static constexpr float STEP = 1.0f / 30.0f;

/** One weapon under test, with its store. */
typedef struct Bench {
    ArmsHands hands;
    Pack_WeaponAmmo ammo;
    Pack_WeaponMode mode;
    int32_t rounds, loaded;
    uint32_t cues; /* of every step so far */
    float power;   /* of the last shot */
} Bench;

/**
 * Sets up a trigger of one kind.
 * @param trigger The kind.
 * @param interval Seconds between two shots.
 * @param windup Seconds to wind up.
 * @return The bench.
 */
static Bench bench(Pack_Trigger trigger, float interval, float windup) {
    return (Bench){.ammo = {.store = PACK_AMMO_POOL},
                   .mode = {.trigger = trigger, .interval = interval, .windup = windup, .cost = 1},
                   .rounds = 100};
}

/**
 * Runs some steps with the trigger held or free and counts the shots.
 * @param b The bench.
 * @param steps The steps to run.
 * @param held Whether the trigger is held.
 * @param repeat The repeat flag of each step.
 * @return The shots.
 */
static int run(Bench *b, int steps, bool held, bool repeat) {
    int shots = 0;
    for (int i = 0; i < steps; i++) {
        const ArmsInput input = {.seconds = STEP, .held = held, .repeat = repeat, .rounds = b->rounds, .loaded = b->loaded};
        const ArmsAnswer answer = Arms_Step(&b->hands, &b->ammo, &b->mode, &input);
        b->rounds = answer.rounds;
        b->loaded = answer.loaded;
        b->cues |= answer.cues;
        if (answer.fired) {
            b->power = answer.power;
            shots++;
        }
    }
    return shots;
}

/**
 * Each kind of trigger fires at its own times.
 */
static void triggers(void) {
    Bench b = bench(PACK_TRIGGER_SINGLE, 0.2f, 0.0f);
    CHECK(run(&b, 60, true, false) == 1 && b.rounds == 99);
    CHECK(run(&b, 1, false, false) == 0 && run(&b, 1, true, false) == 1);
    b = bench(PACK_TRIGGER_SINGLE, 0.2f, 0.0f);
    CHECK(run(&b, 60, true, true) == 10); /* a bot pulls it anew for each shot */

    b = bench(PACK_TRIGGER_AUTO, 0.08f, 0.0f); /* no whole number of frames, and the cadence still holds */
    b.rounds = 1000;
    const int shots = run(&b, 300, true, false);
    CHECK(shots >= 124 && shots <= 126 && b.rounds == 1000 - shots);

    b = bench(PACK_TRIGGER_SPIN, 0.1f, 1.0f);
    CHECK(run(&b, 28, true, false) == 0 && (b.cues & ARMS_CUE_SPIN) != 0);
    CHECK(run(&b, 30, true, false) >= 9);
    CHECK(run(&b, 60, false, false) == 0 && b.hands.wound == 0.0f && b.hands.phase == ARMS_READY);

    b = bench(PACK_TRIGGER_CHARGE, 0.1f, 1.0f);
    CHECK(run(&b, 15, true, false) == 0 && (b.cues & ARMS_CUE_CHARGE) != 0);
    CHECK(run(&b, 1, false, false) == 1 && fabsf(b.power - 0.5f) < 0.01f);
    CHECK(run(&b, 90, true, false) == 0 && run(&b, 1, false, false) == 1 && b.power == 1.0f);
}

/**
 * Rounds, magazine and reload follow each shot.
 */
static void stores(void) {
    Bench b = bench(PACK_TRIGGER_AUTO, STEP, 0.0f);
    b.rounds = 8;
    b.ammo.magazine = 5;
    b.ammo.reload_seconds = 0.5f;
    CHECK(run(&b, 1, true, false) == 0 && b.cues == ARMS_CUE_RELOAD); /* a raised weapon loads first */
    CHECK(run(&b, 14, true, false) == 0 && b.loaded == 0);
    CHECK(run(&b, 2, true, false) <= 1 && b.hands.phase == ARMS_READY);
    CHECK(run(&b, 60, true, false) >= 7 && b.rounds == 0 && b.loaded == 0); /* five, a reload of three, then nothing */
    b.cues = 0;
    CHECK(run(&b, 1, false, false) == 0 && run(&b, 5, true, false) == 0 && b.cues == ARMS_CUE_EMPTY);

    b = bench(PACK_TRIGGER_AUTO, STEP, 0.0f);
    b.ammo.store = PACK_AMMO_NONE;
    b.mode.cost = 0;
    b.rounds = -1;
    CHECK(run(&b, 30, true, false) >= 29 && b.rounds == -1);
    const Pack_WeaponMode dear = {.cost = 10};
    const Pack_WeaponAmmo own = {.store = PACK_AMMO_POOL};
    CHECK(Arms_Armed(&own, &dear, 10) && !Arms_Armed(&own, &dear, 9));
}

/**
 * Every pellet stays in the cone.
 */
static void spreads(void) {
    const MoTechVec3 ways[] = {{0, 0, 1}, {0, 1, 0}, {0.6f, 0, 0.8f}};
    for (size_t w = 0; w < sizeof ways / sizeof ways[0]; w++) {
        for (int i = 0; i <= 10; i++) {
            const MoTechVec3 out = Arms_Spread(ways[w], 10.0f, (float)i / 10.0f, (float)i / 10.0f);
            CHECK(fabsf(motech_vec3_length(out) - 1.0f) < 1e-4f);
            CHECK(motech_vec3_dot(out, ways[w]) > cosf(10.01f * 0.0174533f));
        }
        CHECK(motech_vec3_dot(Arms_Spread(ways[w], 10.0f, 0.3f, 0.0f), ways[w]) > 0.99999f);
    }
}

/**
 * A projectile falls, bounces and turns as its mode says.
 */
static void flights(void) {
    const Pack_Projectile lob = {.speed = 10.0f, .gravity = 10.0f, .life = 2.0f, .bounces = 1};
    ArmsFlight flight = Arms_Launch(&lob, motech_vec3(0, 0, 0), motech_vec3(0, 0, 1));
    const MoTechVec3 next = Arms_Fly(&flight, &lob, nullptr, 0.1f);
    CHECK(fabsf(next.z - 1.0f) < 1e-5f && fabsf(next.y + 0.1f) < 1e-5f && fabsf(flight.left - 1.9f) < 1e-5f);
    CHECK(flight.place.z == 0.0f); /* the caller sweeps from the old place */
    flight.velocity = motech_vec3(0, -5, 5);
    CHECK(Arms_Bounce(&flight, motech_vec3(0, 0, 3), motech_vec3(0, 1, 0)));
    CHECK(flight.velocity.y > 0.0f && flight.velocity.z > 0.0f && flight.place.y > 0.0f);
    CHECK(!Arms_Bounce(&flight, motech_vec3(0, 0, 4), motech_vec3(0, 1, 0)) && flight.place.z == 4.0f);

    const Pack_Projectile seeker = {.speed = 10.0f, .life = 9.0f, .turn_rate = 90.0f};
    const MoTechVec3 goals[] = {{20, 0, 0}, {0, 0, -20}, {0, 20, 1}};
    for (size_t g = 0; g < sizeof goals / sizeof goals[0]; g++) {
        flight = Arms_Launch(&seeker, motech_vec3(0, 0, 0), motech_vec3(0, 0, 1));
        flight.place = Arms_Fly(&flight, &seeker, &goals[g], 0.1f);
        const MoTechVec3 turned = motech_vec3_normalize(flight.velocity);
        CHECK(fabsf(acosf(turned.z) - 9.0f * 0.0174533f) < 0.01f); /* no faster than its rate */
        float nearest = 1e9f;
        for (int i = 0; i < 200; i++) {
            flight.place = Arms_Fly(&flight, &seeker, &goals[g], STEP);
            nearest = fminf(nearest, motech_vec3_length(motech_vec3_sub(goals[g], flight.place)));
        }
        CHECK(nearest < 0.5f && fabsf(motech_vec3_length(flight.velocity) - 10.0f) < 0.01f);
    }
}

/**
 * The lead of a bot and the fall of a splash.
 */
static void bots_and_blasts(void) {
    const MoTechVec3 from = {0, 0, 0}, at = {0, 0, 20}, runs = {5, 0, 0};
    CHECK(Arms_Lead(from, at, runs, 0.0f, 1.0f).x == 0.0f);
    CHECK(fabsf(Arms_Lead(from, at, runs, 10.0f, 1.0f).x - 10.0f) < 1e-4f);
    CHECK(fabsf(Arms_Lead(from, at, runs, 10.0f, 0.5f).x - 5.0f) < 1e-4f);
    const Pack_WeaponMode blast = {.splash_damage = 80.0f, .splash_radius = 4.0f}, bullet = {.damage = 10.0f};
    CHECK(Arms_Splash(&blast, 0.0f) == 80.0f && Arms_Splash(&blast, 2.0f) == 40.0f && Arms_Splash(&blast, 4.0f) == 0.0f);
    CHECK(Arms_Splash(&bullet, 0.0f) == 0.0f);
}

/** Both modes of a weapon have rounds. */
static const bool BOTH[PACK_WEAPON_MODES] = {true, true};

/**
 * The fire button shoots the mode in use, and a weapon of one mode has no second button.
 */
static void primary_fire(void) {
    ArmsHands hands = {0};
    const ArmsButtons fire = {.primary = true}, press = {.pressed = true, .second = true};
    ArmsUse use = Arms_Use(&hands, PACK_SECOND_NONE, 0, BOTH, &fire);
    CHECK(use.mode == 0 && use.held && !use.refused);
    use = Arms_Use(&hands, PACK_SECOND_NONE, 0, BOTH, &press);
    CHECK(use.mode == 0 && !use.held && use.refused);
}

/**
 * With a second trigger each button shoots its own mode, the fire button goes first and a wind up keeps its mode.
 */
static void secondary_fire(void) {
    ArmsHands hands = {.wait = 0.0f, .held = true};
    const ArmsButtons second = {.second = true}, both = {.primary = true, .second = true}, none = {0};
    ArmsUse use = Arms_Use(&hands, PACK_SECOND_FIRE, 0, BOTH, &second);
    CHECK(use.mode == 1 && use.held && !use.refused && !hands.held); /* a fresh press of its own */
    hands.wait = 0.2f;
    CHECK(Arms_Use(&hands, PACK_SECOND_FIRE, 1, BOTH, &none).mode == 1); /* until the next shot may follow */
    hands.wait = 0.0f;
    CHECK(Arms_Use(&hands, PACK_SECOND_FIRE, 1, BOTH, &none).mode == 0);
    CHECK(Arms_Use(&hands, PACK_SECOND_FIRE, 1, BOTH, &both).mode == 0);
    hands.phase = ARMS_WINDING;
    use = Arms_Use(&hands, PACK_SECOND_FIRE, 1, BOTH, &both);
    CHECK(use.mode == 1 && use.held && hands.phase == ARMS_WINDING);
    hands.phase = ARMS_READY;
    const bool dry[PACK_WEAPON_MODES] = {false, true};
    const ArmsButtons bot = {.primary = true, .bot = true};
    use = Arms_Use(&hands, PACK_SECOND_FIRE, 0, dry, &bot);
    CHECK(use.mode == 1 && use.held);
}

/**
 * A press turns to the other mode and back, and a mode without rounds is not turned to.
 */
static void mode_swap(void) {
    ArmsHands hands = {.wait = 0.3f, .wound = 1.0f, .held = true};
    const ArmsButtons press = {.pressed = true, .second = true}, held = {.second = true}, fire = {.primary = true};
    ArmsUse use = Arms_Use(&hands, PACK_SECOND_MODE_SWAP, 0, BOTH, &press);
    CHECK(use.mode == 1 && !use.held && !use.refused);
    CHECK(hands.wait == 0.3f && hands.wound == 0.0f && hands.held); /* the cadence stays, the wind up does not */
    CHECK(Arms_Use(&hands, PACK_SECOND_MODE_SWAP, 1, BOTH, &held).mode == 1); /* holding turns nothing */
    use = Arms_Use(&hands, PACK_SECOND_MODE_SWAP, 1, BOTH, &fire);
    CHECK(use.mode == 1 && use.held);
    CHECK(Arms_Use(&hands, PACK_SECOND_MODE_SWAP, 1, BOTH, &press).mode == 0);
    const bool first[PACK_WEAPON_MODES] = {true, false};
    use = Arms_Use(&hands, PACK_SECOND_MODE_SWAP, 0, first, &press);
    CHECK(use.mode == 0 && use.refused);
}

/**
 * The other ammunition is turned to by a press, left when it runs out, and taken by a bot whose first one is dry.
 */
static void ammo_swap(void) {
    ArmsHands hands = {0};
    const ArmsButtons press = {.pressed = true, .second = true}, none = {0}, bot = {.primary = true, .bot = true};
    CHECK(Arms_Use(&hands, PACK_SECOND_AMMO_SWAP, 0, BOTH, &press).mode == 1);
    const bool spent[PACK_WEAPON_MODES] = {true, false}, other[PACK_WEAPON_MODES] = {false, true};
    CHECK(Arms_Use(&hands, PACK_SECOND_AMMO_SWAP, 1, spent, &none).mode == 0);
    CHECK(Arms_Use(&hands, PACK_SECOND_AMMO_SWAP, 0, other, &none).mode == 0); /* a player chooses */
    CHECK(Arms_Use(&hands, PACK_SECOND_AMMO_SWAP, 0, other, &bot).mode == 1);
}

/**
 * A bow looses as the button is let go, by the share of its draw. A player who may not attack drops the draw.
 */
static void draw_and_release(void) {
    Bench b = bench(PACK_TRIGGER_DRAW, 0.1f, 1.0f);
    CHECK(run(&b, 15, true, false) == 0 && (b.cues & ARMS_CUE_CHARGE) != 0 && b.hands.phase == ARMS_WINDING);
    CHECK(run(&b, 1, false, false) == 1 && fabsf(b.power - 0.625f) < 0.01f && b.rounds == 99);
    CHECK(run(&b, 6, false, false) == 0 && run(&b, 1, true, false) == 0 && run(&b, 1, false, false) == 1);
    CHECK(b.power > ARMS_DRAW_LEAST && b.power < 0.3f); /* a tap still flies */
    CHECK(run(&b, 90, true, false) == 0 && run(&b, 1, false, false) == 1 && b.power == 1.0f);
    CHECK(Arms_LaunchShare(&b.mode, 0.5f) == 0.5f);

    CHECK(run(&b, 30, true, false) == 0 && b.hands.phase == ARMS_WINDING);
    const ArmsInput barred = {.seconds = STEP, .barred = true, .rounds = b.rounds};
    const ArmsAnswer answer = Arms_Step(&b.hands, &b.ammo, &b.mode, &barred);
    CHECK(!answer.fired && answer.rounds == b.rounds && b.hands.phase == ARMS_READY && b.hands.wound == 0.0f);
    CHECK(run(&b, 30, false, false) == 0);
    const Pack_WeaponMode charge = {.trigger = PACK_TRIGGER_CHARGE};
    CHECK(Arms_LaunchShare(&charge, 0.5f) == 1.0f);
}

/**
 * Runs every check.
 * @return 0 when all hold.
 */
int main(void) {
    primary_fire();
    secondary_fire();
    mode_swap();
    ammo_swap();
    draw_and_release();
    triggers();
    stores();
    spreads();
    flights();
    bots_and_blasts();
    return 0;
}
