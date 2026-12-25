/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The simulation steps at a fixed 60 Hz whatever rate the host renders at. The real MoTech engine loop is driven with the
 * frame times of each host rate, a game module counts the steps and game frames the way Game_Tick does, and the record of
 * every step must be the same at every rate. The rates are dynamic: 984 Hz and 37 Hz divide no tick evenly, and no table
 * in the code under test knows any of them. */
#include "game/include/COMMON/FIXED_STEP.H"
#include "motech/engine.h"
#include "sys/sys_public.h"
#include "test_check.h"
#include "test_matrix.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/** Steps recorded from each run: ten seconds of simulation. */
enum { STEPS = 600 };

/** What the simulation did at one step. */
typedef struct {
    bool built;    /**< the step built a game frame */
    uint32_t since; /**< steps since the frame up now, after this one */
    float units;   /**< game time units passed up to and with this step */
} Step;

/** The record of one run. */
typedef struct {
    Step steps[STEPS];
    unsigned ran;      /**< steps the engine ran */
    unsigned refused;  /**< steps of a length the game refuses */
    uint32_t since;    /**< steps since the frame up now */
    float units;       /**< game time units passed */
    unsigned frames;   /**< game frames built */
} Sim;

static Sim s_sim;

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
    if (!Game_IsFixedStep(fixed_dt))
        sim->refused++;
    if (sim->ran >= STEPS)
        return;
    const bool built = Game_StepFrame(&sim->since);
    if (built) {
        sim->frames++;
        sim->units += GAME_FRAME_TIME_UNITS;
    }
    sim->steps[sim->ran++] = (Step){.built = built, .since = sim->since, .units = sim->units};
}

static void sim_render(void *self, double alpha) {
    (void)self;
    const double phase = Game_FramePhase(s_sim.since, alpha);
    Test_Check(phase >= 0.0 && phase <= 1.0, "a render stands in phase 0 to 1");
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
    /* NOLINTNEXTLINE(bugprone-signed-bitwise): the engine's table header macro */
    .table = MOTECH_TABLE_HEADER(MoTechGameModApi),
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
 * @param hz Host rate.
 * @return The host seconds the run took.
 */
static double run_at(unsigned hz) {
    /* NOLINTNEXTLINE(bugprone-signed-bitwise): the engine's table header macro */
    const MoTechEngineConfig config = {.table = MOTECH_TABLE_HEADER(MoTechEngineConfig), .tick_rate = SYS_ENGINE_TICK_RATE};
    MoTechEngine *engine = motech_engine_create(&config);
    Test_Check(engine != nullptr, "the engine is created");
    /* NOLINTNEXTLINE(bugprone-signed-bitwise): the engine's table header macro */
    const MoTechPluginInfo mod = {.table = MOTECH_TABLE_HEADER(MoTechPluginInfo),
                                  .kind = MOTECH_PLUGIN_GAMEMOD,
                                  .api_size = sizeof s_api,
                                  .name = "sim_tick",
                                  .api = &s_api};
    Test_Check(motech_engine_register_plugin(engine, &mod) == MOTECH_OK, "the module registers");
    memset(&s_sim, 0, sizeof s_sim);
    Test_Check(motech_engine_boot(engine) == MOTECH_OK, "the engine boots");
    unsigned frames = 0;
    while (s_sim.ran < STEPS && frames < hz * 20u) {
        Test_Check(motech_engine_advance(engine, 1.0 / (double)hz) >= 0, "the engine advances");
        frames++;
    }
    motech_engine_shutdown(engine);
    motech_engine_destroy(engine);
    return (double)frames / (double)hz;
}

/**
 * Checks one host rate against the record of the 60 Hz host.
 *
 * @param rate Host rate row.
 * @param user The Sim recorded at 60 Hz.
 * @return Zero.
 */
static int check_rate(const TestMatrixRate *rate, void *user) {
    const Sim *reference = user;
    const double seconds = run_at(rate->hz);
    char what[160];
    (void)snprintf(what, sizeof what, "%u Hz host: %u of %u steps ran", rate->hz, s_sim.ran, (unsigned)STEPS);
    Test_Check(s_sim.ran == STEPS, what);
    (void)snprintf(what, sizeof what, "%u Hz host: every step is the fixed step", rate->hz);
    Test_Check(s_sim.refused == 0, what);
    (void)snprintf(what, sizeof what, "%u Hz host: ten seconds of steps take ten host seconds, got %.4f", rate->hz, seconds);
    Test_Check(fabs(seconds - (double)STEPS / (double)GAME_TICK_HZ) <= 1.0 / (double)rate->hz + 1e-9, what);
    for (unsigned i = 0; i < STEPS; ++i) {
        const Step *a = &reference->steps[i], *b = &s_sim.steps[i];
        (void)snprintf(what, sizeof what, "%u Hz host: step %u matches the 60 Hz host", rate->hz, i);
        Test_Check(a->built == b->built && a->since == b->since && a->units == b->units, what);
    }
    printf("sim_tick: %s host: %u steps, %u frames, %.1f units in %.4f s\n", rate->label, s_sim.ran, s_sim.frames,
           (double)s_sim.units, seconds);
    return 0;
}

/**
 * Runs the fixed step checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    Test_Check(Game_IsFixedStep(1.0 / 60.0), "a 60 Hz tick is the step");
    Test_Check(!Game_IsFixedStep(1.0 / 37.0) && !Game_IsFixedStep(1.0 / 984.0) && !Game_IsFixedStep(1.0 / 30.0),
               "a tick of another rate is not the step");
    Test_Check(!Game_IsFixedStep(0.0) && !Game_IsFixedStep(-1.0 / 60.0) && !Game_IsFixedStep(NAN) && !Game_IsFixedStep(INFINITY),
               "a tick of no length, a negative or an unreal one is not the step");

    uint32_t since = 0;
    Test_Check(!Game_StepFrame(&since) && since == 1, "the first step builds nothing");
    Test_Check(Game_StepFrame(&since) && since == 0, "the second step builds a frame");
    Test_Check(fabsf(GAME_FRAME_TIME_UNITS - 0.5f) < 1e-9f, "a frame passes half a game time unit");
    Test_Check(Game_FramePhase(0, 0.0) == 0.0 && Game_FramePhase(0, 0.5) == 0.25 && Game_FramePhase(1, 1.0) == 1.0,
               "the phase runs from a build to the next");
    Test_Check(Game_FramePhase(9, 1.0) == 1.0 && Game_FramePhase(0, NAN) == 0.0 && Game_FramePhase(0, -3.0) == 0.0,
               "the phase stays in 0 to 1");

    static Sim reference;
    (void)run_at(60);
    reference = s_sim;
    Test_Check(reference.ran == STEPS && reference.frames == STEPS / 2u && reference.units == 150.0f,
               "ten seconds are 600 steps, 300 frames and 150 units");
    Test_Check(TestMatrix_EachRate(check_rate, &reference) == 0, "every host rate steps the same simulation");
    puts("sim_tick: ok");
    return 0;
}
