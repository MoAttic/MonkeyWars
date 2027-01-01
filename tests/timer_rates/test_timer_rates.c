/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The timers of the game that count calls, each run tick by tick at every tick rate: the wait of an actor, the fade of a
 * distant prop, the ammunition a hazard drains, the swelling of an inflated player and the blink of the range lights. Each
 * one lasts as long, or comes as often, as on the cartridge. Frag Tag, the respawn prompt and the pack fighters have their
 * checks beside their own tests. */
#include "tick_clock.h"

#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <math.h>
#include <string.h>
extern u32 g_gameFrameCounter;

extern float g_frameElapsedTime;
extern f32 Barrel_UpdateActorController(LevelActor *actor, struct Dest *state, f32 frameStep);
extern s32 Statinst_UpdateDistanceFade(void *prop, void *camera);
extern void Playerai_ApplyPeriodicDamage(void *player, s32 period, s32 kind);
extern void Playerai_StartDamageTimer(void *player, float target, float rate, void *source, int tag);
extern void Playerai_UpdateDamageTimers(void *player, f32 frameStep);
extern void Player_UpdatePlayerEffectLights(SharedPlayer *player);

/* ---- what surrounds the timers ---- */

s32 no_cinema(void) __asm__("__wrap_Cinema_IsSequenceActive");
s32 no_cinema(void) {
    return 0;
}

static int s_rolls; /* the random numbers drawn */
/** Gives a low and a high number in turn, so a blink changes with each roll. */
s32 roll(void) __asm__("__wrap_Graphu64_NextRandom");
s32 roll(void) {
    return s_rolls++ % 2 == 0 ? 0 : 99;
}

f32 no_height(void *actor) __asm__("__wrap_Gobjinst_GetActorHeight");
f32 no_height(void *actor) {
    (void)actor;
    return 0.0f;
}

CVector3 *no_turn(CVector3 *out, void *actor, CVector3 local) __asm__("__wrap_Gobjinst_TransformVectorByActorAim");
CVector3 *no_turn(CVector3 *out, void *actor, CVector3 local) {
    (void)actor;
    *out = local;
    return out;
}

enum { BURST_HITS = 0x40000 };
static bool s_burst;
void take_damage(void *actor, void *state, CDamageInfo *packet) __asm__("__wrap_Playerai_ApplyDamagePacket");
void take_damage(void *actor, void *state, CDamageInfo *packet) {
    (void)actor, (void)state;
    s_burst = s_burst || packet->m_Hits == BURST_HITS;
}

/** Passes one tick, the step of the world with it. */
static void next(int hz) {
    Tick_Next(hz);
    ++g_gameFrameCounter;
    g_frameElapsedTime = Game_StepUnits(1.0 / hz);
}

/* ---- the timers ---- */

/** An actor told to wait thirty frames starts after one second. */
static void check_wait(int hz) {
    enum { WAIT = 30 };
    static LevelActor actor;
    memset(&actor, 0, sizeof actor);
    actor.behavior.pending = WAIT;
    int ticks = 0;
    do {
        next(hz);
        Test_Check(Barrel_UpdateActorController(&actor, &actor.behavior, g_frameElapsedTime) == 0.0f, "an actor waits");
        Test_Check(++ticks <= 2 * hz, "the wait ends");
    } while (actor.behavior.pending != 0);
    Test_Check(Tick_Lasts(ticks, hz, WAIT), "an actor waits as long at any tick rate");
    next(hz);
    Test_Check(Barrel_UpdateActorController(&actor, &actor.behavior, g_frameElapsedTime) == g_frameElapsedTime,
               "and goes on at the step of the world");
}

/** A prop fades in and out over eight frames. */
static void check_prop_fade(int hz) {
    enum { FULL = 8 };
    static StaticModelAnimationDescriptor descriptor;
    static PlacedProp prop;
    static GameplayCamera camera;
    memset(&prop, 0, sizeof prop);
    descriptor.period = 100;
    descriptor.key = 1;
    descriptor.key2 = -1;
    prop.model = &descriptor;
    for (int away = 0; away < 2; ++away) {
        const int end = away != 0 ? 0 : FULL;
        camera.position.x = away != 0 ? 1e6f : 0.0f;
        int ticks = 0;
        Tick_Start();
        while (prop.fade != end) {
            next(hz);
            (void)Statinst_UpdateDistanceFade(&prop, &camera);
            Test_Check(++ticks <= hz, "the fade ends");
        }
        /* All props share one timer, so a fade may start inside a thirtieth and end a tick sooner. */
        Test_Check(Tick_Lasts(ticks, hz, FULL) || Tick_Lasts(ticks + 1, hz, FULL), "a prop fades as long at any tick rate");
    }
}

/** A hazard takes one round of each kind every five frames. */
static void check_drain(int hz) {
    enum { SECONDS = 10, PERIOD = 5, HAZARD = 27, FULL = 100 };
    static SharedPlayer player;
    memset(&player, 0, sizeof player);
    player.actionState = 2;
    for (int kind = 0; kind < 3; ++kind)
        player.ammo[kind] = FULL;
    for (int tick = 0; tick < SECONDS * hz; ++tick) {
        next(hz);
        Playerai_ApplyPeriodicDamage(&player, PERIOD, HAZARD);
    }
    for (int kind = 0; kind < 3; ++kind)
        Test_Check(player.ammo[kind] == FULL - SECONDS * (int)GAME_AUTHORED_HZ / PERIOD,
                   "a hazard drains as much at any tick rate");
}

/** An inflated player swells from his rest to bursting in 38 frames. */
static void check_swelling(int hz) {
    static SharedPlayer player;
    memset(&player, 0, sizeof player);
    player.health = 1000000;
    player.reserve = 1.0f;
    s_burst = false;
    Playerai_StartDamageTimer(&player, 80.0f, 2.0f, nullptr, 1);
    int ticks = 0;
    while (!s_burst) {
        next(hz);
        Playerai_UpdateDamageTimers(&player, g_frameElapsedTime);
        Test_Check(++ticks <= 2 * hz, "he bursts");
    }
    const double frames = (double)ticks * GAME_AUTHORED_HZ / hz;
    Test_Check(frames > 37.0 && frames < 38.0 + 1e-9, "an inflated player bursts as late at any tick rate");
}

/** The range lights blink once a frame as the power runs out, stand still between two frames and are lit before. */
static void check_blink(int hz) {
    enum { SECONDS = 2 };
    static struct CDLight_t lights[2];
    static SharedPlayer player;
    memset(&player, 0, sizeof player);
    for (int slot = 0; slot < 2; ++slot) {
        lights[slot] = (struct CDLight_t){.m_bEnabled = 1};
        player.effectLights[slot] = &lights[slot];
    }
    player.powerupCountdown = 10.0f;
    s_rolls = 0;
    int changes = 0;
    for (int tick = 0; tick < SECONDS * hz; ++tick) {
        const s16 before = lights[0].m_bEnabled;
        next(hz);
        Player_UpdatePlayerEffectLights(&player);
        Test_Check(lights[0].m_bEnabled == lights[1].m_bEnabled, "both lights blink together");
        Test_Check(Tick_Counts() || lights[0].m_bEnabled == before, "a light stands still between two frames");
        changes += lights[0].m_bEnabled != before;
    }
    Test_Check(changes == SECONDS * (int)GAME_AUTHORED_HZ && s_rolls == changes, "the lights blink as often at any tick rate");

    lights[0].m_bEnabled = lights[1].m_bEnabled = 0;
    player.powerupCountdown = 100.0f;
    g_tickSeconds = 0.0;
    Player_UpdatePlayerEffectLights(&player);
    Test_Check(lights[0].m_bEnabled == 1 && lights[1].m_bEnabled == 1, "a power taken anew lights them at once");
}

static const struct {
    const char *name;
    void (*run)(int hz);
} k_timers[] = {
    {"wait", check_wait},         {"prop_fade", check_prop_fade}, {"drain", check_drain},
    {"swelling", check_swelling}, {"blink", check_blink},
};

int main(int argc, char **argv) {
    Test_Check(argc == 2, "one timer is named");
    size_t at = 0;
    while (at < sizeof k_timers / sizeof k_timers[0] && strcmp(argv[1], k_timers[at].name) != 0)
        ++at;
    Test_Check(at < sizeof k_timers / sizeof k_timers[0], "no timer of that name");
    for (int rate = 0; rate < TICK_RATES; ++rate) {
        Tick_Start();
        k_timers[at].run(k_tickRates[rate]);
    }
    return 0;
}
