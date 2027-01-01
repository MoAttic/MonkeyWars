/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Quickmatch draws, refused configs, shuffle and replay cycles and the next game countdown, from
 * several seeds at odd tick rates. */
#include "client/cl_quick_match.h"
#include "poisoned.h"
#include "qcommon/com_rng.h"

enum {
    ARENAS_TAG = 7,
    ARENAS_INDIVIDUAL = 11,
    CYCLES = 24,
    LINE = NATIVE_QUICK_INTRO_LINE_CAPACITY
};

static long long now_ms;

static long long test_clock(void) {
    return now_ms;
}

static int arenas(int kind) {
    return kind == QUICK_MATCH_KIND_FRAG_TAG ? ARENAS_TAG : ARENAS_INDIVIDUAL;
}

static int no_arenas(int kind) {
    (void)kind;
    return 0;
}

static int melee_only(int character) {
    return character == 0 || character == 18;
}

static void take_setup(Digest *digest, const CL_QuickMatchSetup *setup, int bots) {
    Test_Check(setup->kind == QUICK_MATCH_KIND_FRAG_TAG ||
                   setup->kind == QUICK_MATCH_KIND_INDIVIDUAL,
               "a kind");
    Test_Check(setup->arena >= 1 && setup->arena <= arenas(setup->kind), "an arena of the kind");
    Test_Check(setup->bots == bots && setup->skill == 2, "the bots and the default skill");
    for (int i = 0; i < CL_QUICK_COMBATANTS; ++i)
        for (int j = i - i % CL_QUICK_CHARACTER_ROSTER; j < i; ++j)
            Test_Check(setup->characters[i] != setup->characters[j], "no character sits again before all of them sat");
    for (int i = 0; i < CL_QUICK_WEAPON_BYTES; ++i)
        Test_Check(setup->weapons[i] == 1, "every weapon is on");
    Digest_Int(digest, setup->kind);
    Digest_Int(digest, setup->arena);
    Digest_Int(digest, setup->minutes);
    Digest_Int(digest, setup->frag_limit);
    Digest_Int(digest, setup->tag_limit);
    Digest_Bytes(digest, setup->characters, sizeof setup->characters);
    Digest_Bytes(digest, setup->racks, sizeof setup->racks);
    Digest_Bytes(digest, setup->weapons, sizeof setup->weapons);
    Digest_Text(digest, setup->rule);
}

static void take_intro(Digest *digest, unsigned char poison) {
    char mode[LINE], desc[LINE], limit[LINE];
    memset(mode, poison, sizeof mode);
    memset(desc, poison, sizeof desc);
    memset(limit, poison, sizeof limit);
    Test_Check(CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, LINE) == 1, "the intro lines");
    Digest_Text(digest, mode);
    Digest_Text(digest, desc);
    Digest_Text(digest, limit);
}

static void refused(Digest *digest, unsigned char poison) {
    CL_QuickMatchSetup setup;
    int humans;
    char line[LINE];
    memset(&setup, poison, sizeof setup);
    memset(&humans, poison, sizeof humans);
    memset(line, poison, sizeof line);
    Test_Check(!CL_QuickMatch_Shuffle(&setup, arenas, &humans), "no match to shuffle");
    Test_Check(!CL_QuickMatch_FormatIntroOverlay(line, line, line, LINE), "no match to introduce");
    Test_Check(!CL_QuickMatch_Roll(nullptr, arenas) && !CL_QuickMatch_Roll(&setup, nullptr),
               "missing arguments");
    Test_Check(!CL_QuickMatch_Roll(&setup, no_arenas), "an empty arena list");
    Test_Check(Poison_Untouched(&setup, sizeof setup, poison) &&
                   Poison_Untouched(&humans, sizeof humans, poison) &&
                   Poison_Untouched(line, sizeof line, poison),
               "a refusal writes nothing");

    static const char *const bad[] = {"",   "5",  "-1",         "+2",
                                      "2x", " 2", "2147483647", "99999999999999999999"};
    QuickMatchChoices choices;
    memset(&choices, poison, sizeof choices);
    QuickMatch_Defaults(&choices);
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!QuickMatch_FromText(&choices, bad[i]) && choices.skill == 2, "no such skill");
    Test_Check(!QuickMatch_FromText(&choices, nullptr) && !QuickMatch_FromText(nullptr, "1"),
               "no text");
    Test_Check(QuickMatch_FromText(&choices, "0") && choices.skill == 0, "the easiest");
    Test_Check(QuickMatch_FromText(&choices, "4") && choices.skill == 4, "the hardest");

    int last_arena = 0;
    choices.skill = QUICK_MATCH_SKILL_MAX + 1;
    Test_Check(
        !QuickMatch_Roll(Com_RngLocal(COM_RNG_QUICKMATCH), &last_arena, &choices, arenas, &setup) &&
            last_arena == 0 && Poison_Untouched(&setup, sizeof setup, poison),
        "a skill outside the ranks");
    Digest_Int(digest, choices.skill);
}

static void cycles(Digest *digest, unsigned char poison) {
    int expected_humans = 1, expected_bots = QUICK_MATCH_BOTS;
    for (int cycle = 0; cycle < CYCLES; ++cycle) {
        CL_QuickMatchSetup setup;
        memset(&setup, poison, sizeof setup);
        Test_Check(CL_QuickMatch_Roll(&setup, arenas), "a draw");
        take_setup(digest, &setup, QUICK_MATCH_BOTS);
        take_intro(digest, poison);

        const int noted = cycle % 7 - 1, bots = cycle % 19 - 1; /* both sides of the ranges are refused */
        CL_QuickMatch_NoteFighters(noted, bots);
        if (noted >= 0 && bots >= 0 && noted + bots <= CL_QUICK_COMBATANTS) {
            expected_humans = noted;
            expected_bots = bots;
        }
        int humans;
        memset(&humans, poison, sizeof humans);
        memset(&setup, poison, sizeof setup);
        Test_Check(CL_QuickMatch_Shuffle(&setup, arenas, &humans) && humans == expected_humans,
                   "next match");
        take_setup(digest, &setup, expected_bots);
        take_intro(digest, poison);
        Digest_Int(digest, humans);

        Digest before = {1}, after = {1};
        take_intro(&before, poison);
        Test_Check(!CL_QuickMatch_Shuffle(&setup, no_arenas, &humans), "a refused shuffle");
        take_intro(&after, poison);
        Test_Check(before.hash == after.hash, "keeps the running match");

        if (cycle % 5 == 4) {
            CL_QuickMatch_ClearIntroOverlay();
            Test_Check(!CL_QuickMatch_Shuffle(&setup, arenas, &humans),
                       "a stopped match has no next match");
        }
    }
}

static void countdown(Digest *digest, const Cell *cell) {
    char label[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY];
    char shown[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY] = "";
    memset(label, cell->poison, sizeof label);
    CL_QuickMatch_SetClock(test_clock);
    const long long start = 1000;
    now_ms = start;
    CL_QuickMatch_StartNextGameCountdown();
    Test_Check(
        CL_QuickMatch_NextGameStep(label, (int)sizeof label - 1) == CL_QUICK_COUNTDOWN_IDLE &&
            CL_QuickMatch_NextGameStep(nullptr, (int)sizeof label) == CL_QUICK_COUNTDOWN_IDLE &&
            Poison_Untouched(label, sizeof label, cell->poison),
        "no room, no step");
    int tick = 0;
    for (;; ++tick) {
        now_ms = start + (long long)tick * 1000 / cell->hz;
        const int step = CL_QuickMatch_NextGameStep(label, (int)sizeof label);
        Test_Check(step != CL_QUICK_COUNTDOWN_IDLE && tick <= CL_QUICK_NEXT_GAME_SECONDS * cell->hz,
                   "it runs");
        if (strcmp(label, shown) != 0) {
            memcpy(shown, label, sizeof shown);
            Digest_Int(digest, tick);
            Digest_Text(digest, label);
        }
        if (step == CL_QUICK_COUNTDOWN_LAUNCH)
            break;
    }
    Test_Check(tick == CL_QUICK_NEXT_GAME_SECONDS * cell->hz, "it launches after 15 whole seconds");
    Test_Check(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_IDLE,
               "once");

    CL_QuickMatch_StartNextGameCountdown();
    CL_QuickMatch_StopNextGameCountdown();
    Test_Check(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_IDLE,
               "stopped");
    CL_QuickMatch_StartNextGameCountdown();
    now_ms -= 5000;
    Test_Check(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_RUNNING &&
                   strcmp(label, "NEXT GAME (15)") == 0,
               "a clock that steps back holds at 15");
    now_ms += 1000000;
    Test_Check(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_LAUNCH &&
                   strcmp(label, "NEXT GAME (0)") == 0,
               "a stalled frame launches at 0");
    CL_QuickMatch_SetClock(nullptr);
}

static void scenario(Digest *digest, const Cell *cell) {
    Com_RngReseed(cell->seed);
    CL_QuickMatch_SetCharacterData(melee_only);
    refused(digest, cell->poison);
    cycles(digest, cell->poison);
    countdown(digest, cell);
}

static size_t seed_cells(Cell cells[CELLS_MAX]) {
    static const uint64_t seeds[] = {0, 1, 984, UINT64_MAX};
    size_t count = 0;
    for (size_t seed = 0; seed < sizeof seeds / sizeof seeds[0]; ++seed)
        for (size_t rate = 0; rate < MATRIX_RATES; ++rate)
            cells[count++] = (Cell){.hz = Matrix_Rate(rate), .seed = seeds[seed]};
    return count;
}

static const PoisonedMatrix matrices[] = {{"scenario", scenario, seed_cells, true}};
const PoisonedSuite poisoned_suite = {matrices, 1};
