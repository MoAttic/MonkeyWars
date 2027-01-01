/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Stress of the match spec text, the console match request and the Quickmatch draw: garbage and
 * truncated text, short buffers, extreme fields, request churn across threads and the countdown at
 * odd tick rates. */
#include "client/cl_quick_match.h"
#include "client/cl_runner_catalog.h"
#include "client/cl_runner_match.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include <limits.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static const int extremes[] = {INT_MIN, INT_MIN + 1, -1000, -1, 1000, INT_MAX - 1, INT_MAX};
enum { EXTREMES = sizeof extremes / sizeof extremes[0] };

/* A refused parse leaves the spec alone, an accepted one gives a valid spec that reads back from
 * its own text. */
static void parse_holds(const char *text) {
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    spec.map = 33;
    const Com_MatchSpec before = spec;
    char err[24] = "";
    if (!Com_MatchSpecParse(&spec, text, err, sizeof err)) {
        Test_Check(memcmp(&spec, &before, sizeof spec) == 0, "a refusal changes nothing");
        Test_Check(memchr(err, 0, sizeof err) != NULL && err[0], "a refusal gives its reason");
        return;
    }
    char line[256];
    Com_MatchSpec again;
    Test_Check(Com_MatchSpecValidate(&spec, err, sizeof err), "an accepted spec is valid");
    Test_Check(Com_MatchSpecFormat(&spec, line, sizeof line) > 0 &&
                   Com_MatchSpecParse(&again, line, NULL, 0) &&
                   memcmp(&again, &spec, sizeof spec) == 0,
               "the text form reads back");
}

static void spec_text(void) {
    static const char full[] = "map=35 mode=2 players=0 bots=4 skill=4 min=120 frags=999 tags=999 "
                               "views=4 chars=18,-,random,0 weapons=21,cerebral-bore,-,0";
    for (size_t length = 0; length < sizeof full; ++length) {
        char *cut = malloc(length + 1); /* an exact allocation, so a read past the end is seen */
        Test_Check(cut != NULL, "memory");
        memcpy(cut, full, length);
        cut[length] = 0;
        parse_holds(cut);
        parse_holds(full + length);
        free(cut);
    }
    static const char *const bad[] = {"=",
                                      "==",
                                      "map",
                                      "map=",
                                      "=1",
                                      "map=nan",
                                      "map=inf",
                                      "map=36",
                                      "map=-1",
                                      "map=2147483648",
                                      "map=1 map=1",
                                      "bots=2147483647",
                                      "players=-2147483648",
                                      "chars=,",
                                      "chars=1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1",
                                      "weapons=1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1",
                                      "mapx=1",
                                      "ma=1",
                                      "\tmap=1",
                                      "players=0 bots=1"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Com_MatchSpec spec;
        Test_Check(!Com_MatchSpecParse(&spec, bad[i], NULL, 0), "bad match text");
        parse_holds(bad[i]);
    }
    char *longer = malloc(100001);
    Test_Check(longer != NULL, "memory");
    memset(longer, 'a', 100000);
    longer[100000] = 0;
    parse_holds(longer);
    memcpy(longer, "map=", 4);
    parse_holds(longer);
    memcpy(longer, "chars=", 6);
    parse_holds(longer);
    free(longer);
    Com_MatchSpec spec;
    Test_Check(!Com_MatchSpecParse(NULL, "", NULL, 0) && !Com_MatchSpecParse(&spec, NULL, NULL, 0),
               "missing arguments");
}

static void spec_buffers(void) {
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    char whole[256];
    const size_t length = Com_MatchSpecFormat(&spec, whole, sizeof whole);
    Test_Check(length > 0, "formats");
    for (size_t capacity = 1; capacity <= length + 1; ++capacity) {
        char *out = malloc(capacity);
        Test_Check(out != NULL, "memory");
        const size_t made = Com_MatchSpecFormat(&spec, out, capacity);
        Test_Check(capacity > length ? made == length : made == 0 && out[0] == 0,
                   "whole text or nothing");
        free(out);
    }
    for (int i = 0; i < EXTREMES; ++i) {
        const int n = extremes[i];
        Com_MatchSpec hostile = {.map = n,
                                 .mode = n,
                                 .players = n,
                                 .bots = n,
                                 .difficulty = n,
                                 .minutes = n,
                                 .frag_limit = n,
                                 .tag_limit = n,
                                 .viewports = n,
                                 .characters = {n, n, n, n, n, n},
                                 .weapons = {n, n, n, n, n, n}};
        char err[8];
        Test_Check(!Com_MatchSpecValidate(&hostile, err, sizeof err), "extreme fields are refused");
        Test_Check(!Runner_RequestMatch(&hostile, err, sizeof err) && !Runner_MatchPending(),
                   "and never become a request");
        char seats[64];
        const size_t made = Com_MatchCharactersFormat(hostile.characters, seats, sizeof seats);
        Test_Check(made == strlen(seats), "seat text of extreme ids");
        /* The conversion copies every field as it is, both ways. */
        RunnerMatch match;
        Com_MatchSpec back;
        Runner_MatchFromSpec(&match, &hostile);
        Runner_MatchToSpec(&back, &match);
        Test_Check(memcmp(&back, &hostile, sizeof back) == 0, "round trip");
        Test_Check(Runner_SeatWeapon(&match, n) == -1, "no seat at an extreme slot");
    }
    Test_Check(!Com_MatchSpecDemo(SIZE_MAX, &spec) && !Com_MatchSpecDemo(0, NULL) &&
                   Com_MatchCameras(NULL) == 0,
               "outside the demos");
    static const char *const nulls[] = {"2", NULL};
    Test_Check(!Com_MatchSpecDemoArgs(&spec, -1, nulls, NULL, 0) &&
                   !Com_MatchSpecDemoArgs(&spec, INT_MAX, nulls, NULL, 0) &&
                   !Com_MatchSpecDemoArgs(&spec, 2, nulls, NULL, 0) &&
                   !Com_MatchSpecDemoArgs(&spec, 1, NULL, NULL, 0),
               "hostile demo arguments");
}

static Com_MatchSpec valid_spec(int players) {
    Com_MatchSpec spec;
    Com_MatchSpecDefault(&spec);
    spec.players = players;
    spec.bots = players ? COM_MATCH_SEATS - players : COM_MATCH_BOTS_MAX;
    return spec;
}

static void *requester(void *context) {
    (void)context;
    for (int i = 0; i < 2000; ++i) {
        const Com_MatchSpec spec = valid_spec(i % 5);
        Test_Check(Runner_RequestMatch(&spec, NULL, 0), "request");
        Test_Check(Runner_RequestRoundEnd(true, NULL, 0), "round end");
        if (i % 7 == 0)
            Runner_CancelMatch();
        if (i % 11 == 0)
            Runner_CancelRoundEnd();
    }
    return NULL;
}

static void request_churn(void) {
    RunnerMatch match;
    const Com_MatchSpec demo = valid_spec(0), quick = valid_spec(1);
    char err[4];
    Test_Check(!Runner_RequestMatch(NULL, err, sizeof err) &&
                   !Runner_RequestRoundEnd(false, err, sizeof err) && strlen(err) == 3 &&
                   !Runner_RequestRoundEnd(false, NULL, 0),
               "refusals");
    Test_Check(Runner_RequestMatch(&demo, NULL, 0), "a demo");
    Test_Check(!Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, NULL) &&
                   !Runner_TakeConsoleMatch(INT_MIN, &match) && Runner_MatchPending(),
               "a request waits for its owner");
    Test_Check(Runner_TakeConsoleMatch(RUNNER_OWNER_PRESS_ANY_BUTTON, &match) &&
                   match.start == RUNNER_ATTRACT,
               "taken once");
    Test_Check(Runner_RequestMatch(&quick, NULL, 0) &&
                   !Runner_TakeConsoleMatch(RUNNER_OWNER_PRESS_ANY_BUTTON, &match) &&
                   Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &match) &&
                   !Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &match),
               "Quickmatch from the main menu only");

    pthread_t thread;
    Test_Check(pthread_create(&thread, NULL, requester, NULL) == 0, "a thread");
    for (int i = 0; i < 2000; ++i) {
        if (Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &match))
            Test_Check(match.humans + match.bots == RUNNER_SEATS, "a taken request is whole");
        (void)Runner_TakeConsoleRoundEnd();
    }
    Test_Check(pthread_join(thread, NULL) == 0, "joined");
    Runner_CancelMatch();
    Runner_CancelRoundEnd();
    Test_Check(!Runner_MatchPending() && !Runner_TakeConsoleRoundEnd(), "nothing is left");
}

static int arenas_for_every_kind;
static int arena_count(int kind) {
    (void)kind;
    return arenas_for_every_kind;
}
static int melee_always(int character) {
    (void)character;
    return INT_MIN;
}

static void quickmatch_draws(void) {
    MoTechRng random;
    motech_rng_seed(&random, 984, 37);
    QuickMatchChoices choices;
    QuickMatch_Defaults(&choices);
    CL_QuickMatchSetup setup;
    static const int counts[] = {1, 2, 3, 37, 984, INT_MAX};
    static const int last[] = {INT_MIN, -1, 0, 1, 2, INT_MAX};
    CL_QuickMatch_SetCharacterData(melee_always);
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; ++c)
        for (size_t l = 0; l < sizeof last / sizeof last[0]; ++l) {
            arenas_for_every_kind = counts[c];
            for (int round = 0; round < 50; ++round) {
                int arena = last[l];
                Test_Check(QuickMatch_Roll(&random, &arena, &choices, arena_count, &setup),
                           "a draw");
                Test_Check(setup.arena >= 1 && setup.arena <= counts[c] && setup.arena == arena,
                           "an arena of the list");
                Test_Check(counts[c] == 1 || setup.arena != last[l], "not the arena before");
                for (int a = 0; a < QUICK_MATCH_COMBATANTS; ++a)
                    for (int b = a + 1; b < QUICK_MATCH_COMBATANTS && b / QUICK_MATCH_CHARACTERS == a / QUICK_MATCH_CHARACTERS; ++b)
                        Test_Check(setup.characters[a] != setup.characters[b],
                                   "no character again before all of them came");
            }
        }
    CL_QuickMatch_SetCharacterData(NULL);
    static const int empty[] = {INT_MIN, -1, 0};
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; ++i) {
        arenas_for_every_kind = empty[i];
        int arena = 7;
        setup.arena = -7;
        Test_Check(!QuickMatch_Roll(&random, &arena, &choices, arena_count, &setup) && arena == 7 &&
                       setup.arena == -7 && !CL_QuickMatch_Roll(&setup, arena_count),
                   "an empty list draws nothing");
    }
    for (int i = 0; i < EXTREMES; ++i) {
        int arena = 0;
        const QuickMatchChoices hostile = {.skill = extremes[i]};
        Test_Check(!QuickMatch_Roll(&random, &arena, &hostile, arena_count, &setup), "bad skill");
        CL_QuickMatch_NoteFighters(extremes[i], extremes[i]);
    }
    static const char *const bad[] = {
        "", "-0", "+1", " 1", "1 ", "5", "nan", "1.0", "0x1", "4294967297", "99999999999999999999"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        choices.skill = 3;
        Test_Check(!QuickMatch_FromText(&choices, bad[i]) && choices.skill == 3, "bad skill text");
    }
    Test_Check(QuickMatch_FromText(&choices, "0000000000000000000004") && choices.skill == 4,
               "leading zeros");
    Test_Check(!QuickMatch_FromText(NULL, "1") && !QuickMatch_FromText(&choices, NULL) &&
                   !QuickMatch_Roll(NULL, NULL, NULL, NULL, NULL) &&
                   !CL_QuickMatch_Roll(NULL, arena_count) && !CL_QuickMatch_Roll(&setup, NULL),
               "missing arguments");
}

static void quickmatch_overlay(void) {
    CL_QuickMatchSetup setup;
    int humans = 0;
    char mode[NATIVE_QUICK_INTRO_LINE_CAPACITY], desc[NATIVE_QUICK_INTRO_LINE_CAPACITY];
    char limit[NATIVE_QUICK_INTRO_LINE_CAPACITY];
    CL_QuickMatch_ClearIntroOverlay();
    arenas_for_every_kind = 37;
    Test_Check(!CL_QuickMatch_Shuffle(&setup, arena_count, &humans) &&
                   !CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, sizeof mode),
               "no match runs");
    for (int i = 0; i < 500; ++i) {
        Test_Check(CL_QuickMatch_Roll(&setup, arena_count), "roll");
        CL_QuickMatch_NoteFighters(1 + i % 4, i % 12);
        Test_Check(CL_QuickMatch_Shuffle(&setup, arena_count, &humans) && humans == 1 + i % 4 &&
                       setup.bots == i % 12,
                   "shuffle keeps the humans and the bots");
        Test_Check(CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, sizeof mode), "the lines");
        for (int capacity = -1; capacity < 8; ++capacity)
            Test_Check(!CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, capacity),
                       "a short buffer is not a whole line");
        Test_Check(!CL_QuickMatch_FormatIntroOverlay(NULL, desc, limit, sizeof mode), "no line");
        CL_QuickMatch_ClearIntroOverlay();
    }
    Test_Check(!CL_QuickMatch_Shuffle(NULL, arena_count, &humans) &&
                   !CL_QuickMatch_Shuffle(&setup, arena_count, NULL),
               "missing arguments");
    for (int i = 0; i < EXTREMES; ++i) {
        const int n = extremes[i];
        const CL_QuickMatchSetup hostile = {
            .kind = QUICK_MATCH_KIND_TEAM, .minutes = n, .frag_limit = n, .tag_limit = n};
        Test_Check(QuickMatch_FormatIntroLines(&hostile, mode, sizeof mode, desc, sizeof desc,
                                               limit, sizeof limit),
                   "extreme limits still fit");
        const CL_QuickMatchSetup unknown = {.kind = n};
        Test_Check(!QuickMatch_FormatIntroLines(&unknown, mode, sizeof mode, desc, sizeof desc,
                                                limit, sizeof limit),
                   "an unknown kind");
    }
    CL_QuickMatch_LogPlayer(INT_MIN, INT_MAX, NULL);
    CL_QuickMatch_LogPlayer(INT_MIN, INT_MAX, &setup);
}

static long long fake_ms;
static long long fake_clock(void) {
    return fake_ms;
}

/* The results row stepped at odd frame rates launches once, after 15 seconds, and only counts down.
 */
static void countdown_rates(void) {
    static const int rates[] = {1, 37, 60, 984};
    char label[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY];
    CL_QuickMatch_SetClock(fake_clock);
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        const long long begin = 1000000007LL * (long long)r;
        fake_ms = begin;
        CL_QuickMatch_StartNextGameCountdown();
        int previous = CL_QUICK_NEXT_GAME_SECONDS;
        int launches = 0;
        for (long long frame = 0; frame <= 20LL * rates[r]; ++frame) {
            fake_ms = begin + frame * 1000 / rates[r];
            const int state = CL_QuickMatch_NextGameStep(label, sizeof label);
            if (state == CL_QUICK_COUNTDOWN_IDLE)
                continue;
            Test_Check(strncmp(label, "NEXT GAME (", 11) == 0, "the label");
            const int seconds = (int)strtol(label + 11, NULL, 10);
            Test_Check(seconds <= previous && seconds >= 0, "it only counts down");
            previous = seconds;
            if (state == CL_QUICK_COUNTDOWN_LAUNCH) {
                ++launches;
                Test_Check(fake_ms - begin >= 15000, "not early");
            }
        }
        Test_Check(launches == 1 && previous == 0, "one launch");
    }
    fake_ms = 0;
    for (int i = 0; i < 1000; ++i) {
        CL_QuickMatch_StartNextGameCountdown();
        CL_QuickMatch_StopNextGameCountdown();
    }
    Test_Check(CL_QuickMatch_NextGameStep(label, sizeof label) == CL_QUICK_COUNTDOWN_IDLE,
               "stopped");
    CL_QuickMatch_StartNextGameCountdown();
    Test_Check(CL_QuickMatch_NextGameStep(NULL, sizeof label) == CL_QUICK_COUNTDOWN_IDLE &&
                   CL_QuickMatch_NextGameStep(label, INT_MIN) == CL_QUICK_COUNTDOWN_IDLE &&
                   CL_QuickMatch_NextGameStep(label, (int)sizeof label - 1) ==
                       CL_QUICK_COUNTDOWN_IDLE,
               "no room for the label");
    fake_ms = -1000000; /* a clock that went back holds the count at its start */
    Test_Check(CL_QuickMatch_NextGameStep(label, sizeof label) == CL_QUICK_COUNTDOWN_RUNNING &&
                   strcmp(label, "NEXT GAME (15)") == 0,
               "clamped");
    CL_QuickMatch_StopNextGameCountdown();
    CL_QuickMatch_SetClock(NULL);
}

int main(void) {
    Com_RngReseed(1337); /* the Quickmatch wrapper draws from the engine's generator */
    spec_text();
    spec_buffers();
    request_churn();
    quickmatch_draws();
    quickmatch_overlay();
    countdown_rates();
    return 0;
}
