/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The same play gives the same progression bit for bit, whatever memory held before, whatever rate
 * the host renders at and whatever size the trial map is laid out in. The simulation steps at its
 * fixed rate under the real engine loop. */
#include <math.h>
#include <string.h>

#include "game/include/COMMON/FIXED_STEP.H"
#include "motech/engine.h"
#include "progression_fixture.h"
#include "qcommon/com_rng.h"
#include "sys/sys_public.h"
#include "ui/mwui_menu.h"
#include "ui/mwui_theme.h"

enum { POISONS = 2 };
static const uint8_t k_poisons[POISONS] = {0xA5, 0x5A};
static const unsigned k_rates[] = {37, 60, 144, 984};
static const struct {
    unsigned width, height;
} k_sizes[] = {{20000, 10984}, {1337, 777}, {419, 1999}, {640, 480}};

enum {
    RATES = sizeof k_rates / sizeof k_rates[0],
    SIZES = sizeof k_sizes / sizeof k_sizes[0],
    LAYOUT_TRIALS = 18
};

/** What one run is played with. */
typedef struct Input {
    uint64_t seed;
    int character;
    unsigned seconds; /* of the timed trial */
    bool lose_one;    /* loses the trial in the middle of the ladder */
} Input;

/* The match clock of one timed trial under the real engine loop. */
typedef struct Clock {
    uint32_t since;
    unsigned steps, wanted;
    float units;
} Clock;

static Clock s_clock;

static int clock_init(void *self, const MoTechHost *host) {
    (void)self;
    (void)host;
    return MOTECH_OK;
}

static void clock_shutdown(void *self) {
    (void)self;
}

static void clock_tick(void *self, double fixed_dt) {
    Clock *clock = self;
    Test_Check(Game_IsFixedStep(fixed_dt), "the engine runs the fixed step");
    if (clock->steps >= clock->wanted) {
        return;
    }
    clock->steps++;
    if (Game_StepFrame(&clock->since)) {
        clock->units -= GAME_FRAME_TIME_UNITS;
    }
}

static void clock_render(void *self, double alpha) {
    (void)self;
    (void)alpha;
}

static void clock_input(void *self, const MoTechInputEvent *event) {
    (void)self;
    (void)event;
}

static void clock_reseed(void *self, uint64_t seed) {
    (void)self;
    (void)seed;
}

static int clock_state(void *self, MoTechStateSet *out) {
    (void)self;
    memset(out, 0, sizeof *out);
    return MOTECH_OK;
}

static void clock_event(void *self, const MoTechTickEvent *event) {
    (void)self;
    (void)event;
}

static const MoTechGameModApi k_clock_api = {
    .table = FIXTURE_TABLE_HEADER(MoTechGameModApi),
    .self = &s_clock,
    .init = clock_init,
    .shutdown = clock_shutdown,
    .tick = clock_tick,
    .render = clock_render,
    .on_input = clock_input,
    .reseed = clock_reseed,
    .state = clock_state,
    .on_event = clock_event,
};

/** Runs the clock of a timed trial for some seconds on a host of the given rate and returns the
 * units left. */
static float run_clock(unsigned hz, unsigned seconds) {
    const MoTechEngineConfig config = {.table = FIXTURE_TABLE_HEADER(MoTechEngineConfig),
                                       .tick_rate = SYS_ENGINE_TICK_RATE};
    MoTechEngine *engine = motech_engine_create(&config);
    Test_Check(engine != nullptr, "the engine is created");
    const MoTechPluginInfo mod = {.table = FIXTURE_TABLE_HEADER(MoTechPluginInfo),
                                  .kind = MOTECH_PLUGIN_GAMEMOD,
                                  .api_size = sizeof k_clock_api,
                                  .name = "progression_clock",
                                  .api = &k_clock_api};
    Test_Check(motech_engine_register_plugin(engine, &mod) == MOTECH_OK, "the module registers");
    s_clock = (Clock){.wanted = seconds * GAME_TICK_HZ,
                      .units = (float)(TIMED_PRESET_SECONDS * GAME_TIME_UNITS_PER_SECOND) + 0.5f};
    Test_Check(motech_engine_boot(engine) == MOTECH_OK, "the engine boots");
    for (unsigned frame = 0; s_clock.steps < s_clock.wanted && frame < hz * (seconds + 1u);
         frame++) {
        Test_Check(motech_engine_advance(engine, 1.0 / (double)hz) >= 0, "the engine advances");
    }
    Test_Check(s_clock.steps == s_clock.wanted, "the clock ran its steps");
    motech_engine_shutdown(engine);
    motech_engine_destroy(engine);
    return s_clock.units;
}

/** Lays the trial map out in a window and digests where every box landed. */
static uint64_t layout_digest(uint64_t hash, unsigned width, unsigned height, uint8_t poison) {
    static MwuiBox boxes[MWUI_HIT_MAX_BOXES];
    memset(boxes, poison, sizeof boxes);
    const UI_ScreenDef *def = Fixture_Screen(TRIALS_OWNER_CATALOG);
    Test_Check(def != nullptr, "the trial map is registered");
    int focus = 0;
    const MwuiNode *root = def->build(def->state, &focus);
    Test_Check(root != nullptr, "the trial map builds");
    const float scale = fminf((float)width / 320.0f, (float)height / 240.0f);
    const MwuiRect view = {0.0f, 0.0f, (float)width, (float)height};
    const int count =
        mwui_layout(root, mwui_theme_shared(), view, scale, boxes, MWUI_HIT_MAX_BOXES);
    Test_Check(count > 0, "the trial map lays out");
    int stages = 0;
    for (int i = 0; i < count; i++) {
        const MwuiBox *box = &boxes[i];
        const float rect[4] = {box->rect.x0, box->rect.y0, box->rect.x1, box->rect.y1};
        hash = Fixture_Hash(hash, &box->node->id, sizeof box->node->id);
        hash = Fixture_Hash(hash, &box->node->alpha, sizeof box->node->alpha);
        hash = Fixture_Hash(hash, rect, sizeof rect);
        if (box->focusable && box->node->id >= TRIALS_ID_LEVEL_FIRST &&
            box->node->id < TRIALS_ID_LEVEL_FIRST + TRIALS) {
            stages++;
            Test_Check(rect[0] >= 0.0f && rect[1] >= 0.0f && rect[2] <= view.x1 &&
                           rect[3] <= view.y1,
                       "every stage is inside the window");
            Test_Check(mwui_hit(boxes, count, (rect[0] + rect[2]) * 0.5f,
                                (rect[1] + rect[3]) * 0.5f) == box->node->id,
                       "every stage takes the pointer at its own place");
        }
    }
    Test_Check(stages > 0, "the map has stages to press");
    return hash;
}

/** Plays the ladder, four cups, one match and one timed trial, and digests what is left. */
static uint64_t play(const Input *input, uint8_t poison, unsigned hz, unsigned width,
                     unsigned height) {
    Fixture_Boot(poison);
    Com_RngReseed(input->seed);
    Fixture_Seat(0, input->character);
    uint64_t hash = FIXTURE_HASH_START;

    for (int trial = 0; trial < TRIALS; trial++) {
        const bool won = !(input->lose_one && trial == LAYOUT_TRIALS);
        (void)Fixture_PlayTrial(MODE_ONE_PLAYER, trial, won);
        hash = Fixture_HashProfile(hash, &g_localPlayerProfiles[0]);
        if (trial == LAYOUT_TRIALS) {
            TrialsCatalog catalog;
            memset(&catalog, poison, sizeof catalog);
            Test_Check(G_TrialsCatalog(&catalog) == MOTECH_OK, "the map is read");
            hash = Fixture_Hash(hash, catalog.stage, sizeof catalog.stage);
            hash = Fixture_Hash(hash, catalog.next, sizeof catalog.next);
            hash = Fixture_Hash(hash, &catalog.focus, sizeof catalog.focus);
            hash = layout_digest(hash, width, height, poison);
        }
    }

    for (int cup = 0; cup < CUPS; cup++) {
        ScenarioSetup_SetCupCategory(cup);
        ScenarioSetup_ClearFlagBits();
        ScenarioSetup_SetCupStageCount(0);
        while (ScenarioSetup_StartRandomCupStage() != 0) {
            hash = Fixture_Hash(hash, &g_selectedLevelId, sizeof g_selectedLevelId);
        }
        hash =
            Fixture_Hash(hash, g_scenarioCupProgress.played, sizeof g_scenarioCupProgress.played);
    }

    g_gameSettings.counters.timeLimit = run_clock(hz, input->seconds);
    Test_Check(Fixture_PlayTrial(MODE_TIMED, 2, true) == MOTECH_OK, "a timed trial");
    Test_Check(g_localPlayerProfiles[0].times[2] == (s32)input->seconds, "the time taken is kept");
    s32 awarded[2];
    memset(awarded, poison, sizeof awarded);
    Frontend_AwardMatchAchievements(0, awarded);
    Achieve_UpdateUnlockTiers(0);
    const char *rank = Match_UpdateRankText(0);
    hash = Fixture_Hash(hash, rank, strlen(rank));
    hash = Fixture_Hash(hash, awarded, sizeof awarded);
    const int cheats = Cheat_Total();
    hash = Fixture_Hash(hash, &cheats, sizeof cheats);
    for (int i = 0; i < PROFILES; i++) {
        hash = Fixture_HashProfile(hash, &g_localPlayerProfiles[i]);
    }
    return hash;
}

static void check_matrix(void) {
    const Input input = {.seed = 42, .character = 0, .seconds = 10, .lose_one = false};
    uint64_t by_size[SIZES];
    for (int size = 0; size < SIZES; size++) {
        for (int rate = 0; rate < RATES; rate++) {
            uint64_t digest[POISONS];
            for (int poison = 0; poison < POISONS; poison++) {
                digest[poison] = play(&input, k_poisons[poison], k_rates[rate], k_sizes[size].width,
                                      k_sizes[size].height);
            }
            Test_Check(digest[0] == digest[1], "poisoned fresh runs agree bit for bit");
            if (rate == 0) {
                by_size[size] = digest[0];
            }
            Test_Check(digest[0] == by_size[size], "the host rate changes nothing");
        }
        for (int other = 0; other < size; other++) {
            Test_Check(by_size[other] != by_size[size], "each window size lays out its own map");
        }
    }
}

static void check_inputs(void) {
    static const Input inputs[] = {
        {.seed = 42, .character = 0, .seconds = 10, .lose_one = false},
        {.seed = 43, .character = 0, .seconds = 10, .lose_one = false},
        {.seed = 42, .character = 1, .seconds = 10, .lose_one = false},
        {.seed = 42, .character = 0, .seconds = 11, .lose_one = false},
        {.seed = 42, .character = 0, .seconds = 10, .lose_one = true},
    };
    enum { INPUTS = sizeof inputs / sizeof inputs[0] };
    uint64_t digest[INPUTS];
    for (int i = 0; i < INPUTS; i++) {
        digest[i] = play(&inputs[i], k_poisons[0], 60, 640, 480);
        Test_Check(digest[i] == play(&inputs[i], k_poisons[1], 60, 640, 480),
                   "each input agrees with itself");
        for (int other = 0; other < i; other++) {
            Test_Check(digest[i] != digest[other], "different play leaves a different digest");
        }
    }
}

void Test_Determinism(void) {
    check_matrix();
    check_inputs();
}
