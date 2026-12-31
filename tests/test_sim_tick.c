/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The simulation steps at the rate it is given, whatever rate the host renders at. The real MoTech engine loop is driven
 * with the frame times of each host rate at each tick rate, a game module steps the way Game_Tick does, and the record of
 * every step must be the same at every host rate. The rates are dynamic: 984 Hz and 37 Hz divide no tick evenly, and no
 * table in the code under test knows any of them. */
#include "game/include/COMMON/FIXED_STEP.H"
#include "motech/engine.h"
#include "qcommon/com_format.h"
#include "test_check.h"
#include "test_matrix.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/** Seconds of simulation in each run, the fastest tick rate, and the ticks the engine runs at most in one host frame. */
enum { SECONDS = 10, FASTEST = 240, TICKS_A_FRAME = 8 };

/** The record of one run. */
typedef struct {
    float units[SECONDS * FASTEST]; /**< game time units passed up to and with each step */
    unsigned wanted;                /**< steps of the run */
    unsigned ran;                   /**< steps the engine ran */
    unsigned refused;               /**< steps of another length than the rate asks for */
    double length;                  /**< seconds of one step at the rate */
    float passed;                   /**< game time units passed */
} Sim;

static Sim s_sim;

/** The engine's table header, built with an unsigned shift count. */
#define SIM_TABLE_HEADER(type) {(uint32_t)sizeof(type), (MOTECH_ABI_MAJOR << 16U) | MOTECH_ABI_MINOR}

static int sim_init(void *self, const MoTechHost *host) {
    (void)self;
    (void)host;
    return MOTECH_OK;
}

static void sim_shutdown(void *self) {
    (void)self;
}

static void sim_tick(void *self, double fixed_dt) {
    Sim *sim = self;
    if (!Game_IsTickLength(fixed_dt) || fabs(fixed_dt - sim->length) > 1e-12)
        sim->refused++;
    if (sim->ran >= sim->wanted)
        return;
    sim->passed += Game_StepUnits(fixed_dt);
    sim->units[sim->ran++] = sim->passed;
}

static void sim_render(void *self, double alpha) {
    (void)self;
    Test_Check(alpha >= 0.0 && alpha <= 1.0, "a render stands between two ticks");
}

static void sim_input(void *self, const MoTechInputEvent *event) {
    (void)self;
    (void)event;
}

static void sim_reseed(void *self, uint64_t seed) {
    (void)self;
    (void)seed;
}

static int sim_state(void *self, MoTechStateSet *out) {
    (void)self;
    *out = (MoTechStateSet){0};
    return MOTECH_OK;
}

static void sim_event(void *self, const MoTechTickEvent *event) {
    (void)self;
    (void)event;
    Test_Check(false, "a module that emits no event receives none");
}

static const MoTechGameModApi s_api = {
    .table = SIM_TABLE_HEADER(MoTechGameModApi),
    .self = &s_sim,
    .init = sim_init,
    .shutdown = sim_shutdown,
    .tick = sim_tick,
    .render = sim_render,
    .on_input = sim_input,
    .reseed = sim_reseed,
    .state = sim_state,
    .on_event = sim_event,
};

/**
 * Runs the engine loop with one host frame every 1 / hz seconds until the record is full.
 *
 * @param sim_hz Tick rate.
 * @param hz Host rate.
 * @return The host seconds the run took.
 */
static double run_at(unsigned sim_hz, unsigned hz) {
    const MoTechEngineConfig config = {.table = SIM_TABLE_HEADER(MoTechEngineConfig),
                                       .tick_rate = {.ticks = sim_hz, .period_ns = MOTECH_NS_PER_SECOND}};
    MoTechEngine *engine = motech_engine_create(&config);
    Test_Check(engine != nullptr, "the engine is created");
    const MoTechPluginInfo mod = {.table = SIM_TABLE_HEADER(MoTechPluginInfo),
                                  .kind = MOTECH_PLUGIN_GAMEMOD,
                                  .api_size = sizeof s_api,
                                  .name = "sim_tick",
                                  .api = &s_api};
    Test_Check(motech_engine_register_plugin(engine, &mod) == MOTECH_OK, "the module registers");
    memset(&s_sim, 0, sizeof s_sim);
    s_sim.wanted = SECONDS * sim_hz;
    s_sim.length = 1.0 / (double)sim_hz;
    Test_Check(motech_engine_boot(engine) == MOTECH_OK, "the engine boots");
    unsigned frames = 0;
    while (s_sim.ran < s_sim.wanted && frames < hz * SECONDS * 2u) {
        Test_Check(motech_engine_advance(engine, 1.0 / (double)hz) >= 0, "the engine advances");
        frames++;
    }
    motech_engine_shutdown(engine);
    motech_engine_destroy(engine);
    return (double)frames / (double)hz;
}

/** A tick rate and the record of its run on a host of the same rate. */
typedef struct {
    unsigned hz;
    Sim reference;
} Rate;

/**
 * Checks one host rate against the reference of the tick rate.
 *
 * @param host Host rate row.
 * @param user The Rate under test.
 * @return Zero.
 */
static int check_host(const TestMatrixRate *host, void *user) {
    const Rate *rate = user;
    if (rate->hz > host->hz * TICKS_A_FRAME)
        return 0; /* past the ticks the engine runs in one host frame the game slows down, by design of the engine */
    const double seconds = run_at(rate->hz, host->hz);
    char what[160];
    Com_Text(what, sizeof what, "%u ticks on a %u Hz host: %u of %u steps ran", rate->hz, host->hz, s_sim.ran, s_sim.wanted);
    Test_Check(s_sim.ran == s_sim.wanted && s_sim.refused == 0, what);
    Com_Text(what, sizeof what, "%u ticks on a %u Hz host: ten seconds take ten host seconds, got %.4f", rate->hz, host->hz,
             seconds);
    Test_Check(fabs(seconds - SECONDS) <= 1.0 / (double)host->hz + 1e-9, what);
    Com_Text(what, sizeof what, "%u ticks on a %u Hz host: every step is that of the reference", rate->hz, host->hz);
    Test_Check(memcmp(s_sim.units, rate->reference.units, s_sim.wanted * sizeof s_sim.units[0]) == 0, what);
    return 0;
}

/**
 * Runs the step checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    Test_Check(!Game_IsTickLength(0.0) && !Game_IsTickLength(-1.0 / 60.0) && !Game_IsTickLength((double)NAN) &&
                   !Game_IsTickLength((double)INFINITY),
               "a tick of no length, a negative or an unreal one is no step");
    static const unsigned rates[] = {30, 60, 120, 240, 37, 144};
    static Rate rate;
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        rate.hz = rates[i];
        (void)run_at(rate.hz, rate.hz);
        rate.reference = s_sim;
        Test_Check(s_sim.ran == SECONDS * rate.hz && fabsf(s_sim.passed - 150.0f) < 0.01f,
                   "ten seconds pass 150 units at any tick rate");
        Test_Check(TestMatrix_EachRate(check_host, &rate) == 0, "every host rate steps the same simulation");
        printf("sim_tick: %u ticks a second: %u steps, %.4f units in %d s, the same on every host\n", rate.hz,
               rate.reference.ran, (double)rate.reference.passed, SECONDS);
    }
    puts("sim_tick: ok");
    return 0;
}
