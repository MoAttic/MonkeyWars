/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Matches of every mode one after the other in one program, over every arena, 1 to 16 fighters and a full match, people and
 * bots, teams of every split, every skill, every weapon and the frame rates 30, 60, 120 and 144 Hz. They start the way players
 * start them: Quickmatch, Create Match, the random arenas, the Gauntlet, the console, the demo and the Trials.
 *
 * Nothing is random from one run to the next. Every match of the matrix comes back after other matches than the first time and has
 * to play alike, so whatever one match leaves for the next shows here. The sanitizers watch all of it.
 *
 * The program plays one of four parts, which its argument names from 0. Each part has every mode and every way to start, and
 * together they play the whole matrix.
 */
#include "PORT/ARENA_ROTATION.H"
#include "PORT/RUNNER_MATCH.H"
#include "client/cl_runner_match.h"
#include "modes/modes.h"
#include "modes/tests/mode_sample.h"
#include "motech/cvar.h"
#include "motech/status.h"
#include "qcommon/com_matchspec.h"
#include "soak_arena.h"
#include "soak_match.h"
#include "soak_starts.h"
#include "test_check.h"
#include "ui/screens/headcount.h"

#include <string.h>
#include <time.h>

enum { KINDS = MODES_KIND_FIRST + 1, COUNTS = 17, RATES = 4, SKILLS = 5, LEVELS = 36, TRIALS = 36, PARTS = 4 };
enum { MATCH_TICKS = 12, WHEEL_TICKS = 45, SHORT_TICKS = 6, PLANS = KINDS * COUNTS * RATES };

static const int k_rates[RATES] = {30, 60, 120, 144};

static int s_part;
static int s_matches;
static int s_falls;

/** Tells whether the part that plays has an item of a list, which goes to the parts in even runs. */
static bool ours(int item, int count) { return item * PARTS / count == s_part; }

/** Tells whether the part has a match of the matrix. The seat counts go to the parts in turn, each with every mode. */
static bool our_match(int match) { return match / KINDS % PARTS == s_part; }

/** Gives the fighters of a place of the matrix: 1 to 16, then a full match. */
static int count_of(int place) { return place < COUNTS - 1 ? place + 1 : COM_SEAT_MAX; }

/** Gives how many of the fighters are people: none, one, half or as many as sit at one machine. */
static int people_of(int fighters, int way) {
    const int wanted[] = {0, 1, fighters / 2, fighters};
    const int people = wanted[way % 4];
    const int most = fighters < COM_SEAT_LOCAL_MAX ? fighters : COM_SEAT_LOCAL_MAX;
    return people < most ? people : most;
}

static SoakResult play(const SoakPlan *plan) {
    const SoakResult result = Soak_Play(plan);
    s_matches++;
    s_falls += result.falls;
    return result;
}

/* ---- Create Match: every mode with every count at every rate */

/** Gives the game time of a match: the wheel of Frag Tag turns long for a few fighters, and a full match shows all in a moment. */
static int ticks_of(int kind, int fighters) {
    if (kind == MODES_KIND_FRAG_TAG && fighters < 4) {
        return WHEEL_TICKS;
    }
    return fighters == COM_SEAT_MAX ? SHORT_TICKS : MATCH_TICKS;
}

/** Plays one match of the matrix. The rate alone changes from one plan to the next, so four in a row are one match. */
static SoakResult play_create(int number) {
    const int match = number / RATES;
    const int kind = match % KINDS;
    const int count = match / KINDS;
    const bool rounds = kind == MODES_KIND_FIRST; /* the last side left wins a round, so there are two at least */
    const int fighters = rounds && count == 0 ? 2 : count_of(count);
    const int people = people_of(fighters, match);
    static const int goals[] = {1, 0, 3, 100, 5};
    SoakPlan plan = {.start = "create match",
                     .kind = kind,
                     .people = people,
                     .bots = fighters - people,
                     .goal = kind < MODES_KIND_FIRST ? goals[(match / 2) % 5] : 0,
                     .hz = k_rates[number % RATES],
                     .ticks = ticks_of(kind, fighters),
                     .end = (SoakEnd)((match / 3) % (rounds ? 1 : 3)), /* a round has a clock of minutes */
                     .seed = (uint64_t)match * 7919u + 1,
                     .friendly = match % 2 == 0};
    const SoakCreate choice = {.skill = match % SKILLS,
                               .minutes = plan.end == SOAK_END_CLOCK ? 1 : 0,
                               .teams = 2 + match % 4,
                               .split = rounds ? SOAK_SPLIT_TURNS : (SoakSplit)((match / 5) % SOAK_SPLITS)};
    Soak_MainMenu();
    Soak_SeatCreate(&plan, &choice);
    Soak_StartCreate(&plan, match % Arenas_Count(kind));
    Soak_CheckWeapons(&plan, -1);
    return play(&plan);
}

static SoakResult s_first[PLANS];

/** Plays the matrix and notes what every match left. The four rates of a match see the same falls and the same end. */
static void create_matches(void) {
    for (int i = 0; i < PLANS; i++) {
        if (!our_match(i / RATES)) {
            continue;
        }
        s_first[i] = play_create(i);
        const SoakResult *slowest = &s_first[i - i % RATES];
        /* The wheel of Frag Tag stands still between two authored frames, so its monkey may come one tick apart. */
        const bool even = i / RATES % KINDS != MODES_KIND_FRAG_TAG;
        const bool alike = s_first[i].falls == slowest->falls && s_first[i].at_goal == slowest->at_goal;
        if (even && !alike) {
            (void)fprintf(stderr, "create match %d fell %d times at %d Hz, and %d times at %d Hz\n", i, s_first[i].falls, k_rates[i % RATES],
                          slowest->falls, k_rates[0]);
            Test_Check(false, "a match goes the same way at every frame rate");
        }
    }
}

/** Plays every match of the matrix backward, each at the next rate, after all the other starts: a match leaves the same whatever
 * played before it. */
static void create_matches_again(void) {
    for (int match = PLANS / RATES - 1; match >= 0; match--) {
        const int i = match * RATES + match % RATES;
        if (!our_match(match)) {
            continue;
        }
        const SoakResult again = play_create(i);
        if (again.digest != s_first[i].digest) {
            (void)fprintf(stderr, "create match %d of %d fell %d times, then %d\n", i, (int)PLANS, s_first[i].falls, again.falls);
        }
        Test_Check(again.digest == s_first[i].digest, "a match plays the same after any other match");
    }
}

/* ---- no fighters at all */

/** A match needs a fighter, and both the headcount page and the console say so before anything starts. */
static void nobody(void) {
    char why[128] = "";
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    spec.players = spec.bots = spec.viewports = 0;
    const Headcount none = {0};
    Test_Check(!Runner_RequestMatch(&spec, why, sizeof why) && why[0] != '\0' && !Runner_MatchPending(), "the console seats no empty match");
    Test_Check(!Headcount_Fits(&Headcount_Choice()->limits, none), "nor does the headcount page");
}

/* ---- the rotations */

static void rotations(void) {
    static const SoakCreate choice = {.skill = 2, .teams = 2};
    for (int kind = 0; kind < KINDS; kind++) {
        SoakPlan plan = {.start = "gauntlet", .kind = kind, .people = 1, .bots = 3, .ticks = SHORT_TICKS};
        bool seen[LEVELS] = {false};
        int played = 0;
        Soak_MainMenu();
        Soak_SeatCreate(&plan, &choice);
        Rotation_Start(ROTATION_GAUNTLET, kind);
        for (;; played++) {
            plan.seed = (uint64_t)(kind * LEVELS + played);
            plan.hz = k_rates[played % RATES];
            if (!Soak_StartNext(&plan)) {
                break;
            }
            Soak_Require(&plan, plan.level >= 0 && plan.level < LEVELS && !seen[plan.level], "a Gauntlet plays each arena once");
            seen[plan.level] = true;
            (void)play(&plan);
        }
        Soak_Require(&plan, played == Arenas_Count(kind) && !Rotation_Leads(), "and all of them");

        plan.start = "random arenas";
        plan.level = -1;
        Soak_MainMenu();
        Soak_SeatCreate(&plan, &choice);
        Rotation_Start(ROTATION_RANDOM, kind);
        for (int match = 0, before = -1; match < 2 * RATES; match++) {
            plan.seed = (uint64_t)(kind * LEVELS + match);
            plan.hz = k_rates[match % RATES];
            Soak_Require(&plan, Soak_StartNext(&plan) && plan.level != before, "the random arenas never repeat at once");
            before = plan.level;
            (void)play(&plan);
        }
    }
}

/* ---- Quickmatch, the console and the demo, each after the others */

static void quick_starts(void) {
    static const int goals[] = {0, 1, 5, 100, 127, 128, 200, 255, 256, 300, 999};
    enum { GOALS = sizeof goals / sizeof goals[0], ROUNDS = 88 };
    for (int i = 0; i < ROUNDS; i++) {
        if (!ours(i, ROUNDS)) {
            continue;
        }
        const int fighters = 2 + i % 15; /* two make a match */
        const SoakPlan base = {.hz = k_rates[i % RATES], .ticks = SHORT_TICKS, .seed = (uint64_t)i + 1};

        SoakPlan console = base;
        console.people = people_of(fighters, i / 2);
        console.bots = fighters - console.people;
        console.kind = i % 2 == 0 ? MODES_KIND_BLOOD_LUST : MODES_KIND_FRAG_TAG;
        console.level = i % LEVELS;
        console.goal = goals[i % GOALS];
        const SoakCreate choice = {.skill = i % SKILLS, .minutes = i == 0 ? 120 : i % 7 == 0};
        Soak_MainMenu();
        Soak_StartConsole(&console, &choice, i % SOAK_WEAPONS);
        if (console.people == 0) {
            console.end = SOAK_END_QUIT; /* a demo ends with a press */
        }
        (void)play(&console);

        /* A team match leaves its sides to whatever comes next. */
        SoakPlan sides = base;
        sides.start = "create match before a demo";
        sides.kind = i % 2 == 0 ? MODES_KIND_CAPTURE_THE_FLAG : MODES_KIND_TEAM_BLOOD_LUST;
        sides.people = 1;
        sides.bots = 4;
        sides.goal = 3;
        const SoakCreate uneven = {.skill = i % SKILLS, .teams = 2 + i % 4, .split = (SoakSplit)(i % SOAK_SPLITS)};
        if (i % 2 == 0) {
            Soak_MainMenu();
            Soak_SeatCreate(&sides, &uneven);
            Soak_StartCreate(&sides, i % Arenas_Count(sides.kind));
            Soak_CheckWeapons(&sides, -1);
            (void)play(&sides);
        }

        /* The title stands behind the main menu, and a demo starts there with no menu before it. */
        SoakPlan demo = base;
        Soak_StartDemo(&demo);
        Soak_CheckWeapons(&demo, -1);
        (void)play(&demo);

        SoakPlan quick = base;
        quick.people = people_of(fighters, i / 3);
        quick.bots = fighters - quick.people;
        Soak_MainMenu();
        Soak_StartQuickmatch(&quick);
        Soak_CheckWeapons(&quick, -1);
        (void)play(&quick);
    }
}

/* ---- the Trials */

static void trials(void) {
    int played[5] = {0};
    for (int mode = 1; mode <= 4; mode++) {
        for (int trial = 0; trial < TRIALS; trial++) {
            SoakPlan plan = {.play_mode = mode, .hz = k_rates[(trial + mode) % RATES], .ticks = 2 * SHORT_TICKS, .seed = (uint64_t)trial};
            if (!ours(trial, TRIALS)) {
                continue;
            }
            Soak_MainMenu();
            if (!Soak_StartTrial(&plan, trial, trial % 2 == 0 && mode == 2)) {
                continue;
            }
            Soak_CheckWeapons(&plan, -1);
            played[mode]++;
            (void)play(&plan);
        }
    }
    Test_Check(played[1] == TRIALS / PARTS && played[2] > 0, "every Trial of one player starts, and those of two");
}

static void climbs(void) {
    enum { CLIMBS = 8, ROOMS = 16 };
    for (int climb = 0; climb < CLIMBS; climb++) {
        if (!ours(climb, CLIMBS)) {
            continue;
        }
        SoakPlan plan = {.hz = k_rates[climb % RATES], .ticks = 2 * SHORT_TICKS, .seed = (uint64_t)climb + 1};
        Soak_MainMenu();
        Soak_BeginClimb(&plan, 1 + climb % 2);
        for (int room = 0; room < ROOMS; room++) {
            plan.seed++;
            /* A room has minutes on its clock, and the console runs through all of them to end it. */
            plan.end = room % 4 == 0 ? SOAK_END_GOAL : SOAK_END_QUIT;
            if (!Soak_StartRoom(&plan, room % 3 == 1)) {
                break;
            }
            Soak_CheckWeapons(&plan, -1);
            (void)play(&plan);
            Soak_FinishRoom(&plan, room % 5 != 4);
        }
    }
}

int main(int argc, char **argv) {
    Test_Check(argc == 2 && Com_MatchParseInt(argv[1], 0, PARTS - 1, &s_part), "the argument names a part from 0 to 3");
    MoTechEngine *engine = Soak_ArenaOpen();
    /* No engine loop runs to take a pinned seed, so each start seeds its own match. */
    Test_Check(motech_cvar_set(motech_engine_cvars(engine), "g_rngSeed", "0") == MOTECH_OK, "no seed is pinned");
    Test_Check(Modes_Register(&k_mode_sample) == MOTECH_OK, "a mode with rounds stands beside those of the cartridge");
    static const struct {
        const char *name;
        void (*run)(void);
    } parts[] = {{"nobody", nobody},       {"create match", create_matches}, {"rotations", rotations},
                 {"quick", quick_starts},  {"trials", trials},               {"climbs", climbs},
                 {"create match again", create_matches_again}};
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++) {
        const clock_t start = clock();
        parts[i].run();
        (void)printf("%s: %d matches so far, %.2f s\n", parts[i].name, s_matches, (double)(clock() - start) / CLOCKS_PER_SEC);
    }
    Soak_ArenaClose(engine);
    (void)printf("mode_combination_soak part %d: %d matches, %d falls\n", s_part, s_matches, s_falls);
    return 0;
}
