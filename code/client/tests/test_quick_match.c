/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Quickmatch draw on arena lists of any length, its refusals and its repeatability, the pause menu shuffle, the
 * intro lines, and the NEXT GAME countdown stepped at odd frame rates from an injected clock. */
#include "client/cl_quick_match.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include <limits.h>
#include <string.h>

static int arenas;
static long long now_ms;

static int arena_count(int kind) {
    (void)kind;
    return arenas;
}

static long long test_clock(void) { return now_ms; }

static int melee_only(int character) { return character % 2 == 0; }

static bool same_setup(const CL_QuickMatchSetup *a, const CL_QuickMatchSetup *b) {
    return a->kind == b->kind && a->arena == b->arena && a->minutes == b->minutes && a->frag_limit == b->frag_limit &&
           a->tag_limit == b->tag_limit && a->bots == b->bots && a->skill == b->skill &&
           memcmp(a->characters, b->characters, sizeof a->characters) == 0 &&
           memcmp(a->weapons, b->weapons, sizeof a->weapons) == 0 && strcmp(a->rule, b->rule) == 0;
}

static void any_arena_count(void) {
    static const int counts[] = {1, 2, 37, 984, 20000, INT_MAX};
    const QuickMatchChoices choices = {.skill = QUICK_MATCH_SKILL_MAX};
    for (size_t c = 0; c < sizeof counts / sizeof counts[0]; ++c) {
        MoTechRng first, again;
        int first_last = 0, again_last = 0;
        arenas = counts[c];
        motech_rng_seed(&first, 37, c);
        motech_rng_seed(&again, 37, c);
        for (int draw = 0; draw < 64; ++draw) {
            const int before = first_last;
            CL_QuickMatchSetup a, b;
            Test_Check(QuickMatch_Roll(&first, &first_last, &choices, arena_count, &a) &&
                           QuickMatch_Roll(&again, &again_last, &choices, arena_count, &b),
                       "a draw");
            Test_Check(same_setup(&a, &b), "one seed draws one match");
            Test_Check(a.arena >= 1 && a.arena <= arenas && a.arena == first_last, "the arena is listed");
            Test_Check(arenas == 1 || a.arena != before, "an arena does not come twice in a row");
            Test_Check(a.bots == QUICK_MATCH_BOTS && a.skill == QUICK_MATCH_SKILL_MAX, "bots at the chosen skill");
            for (int i = 0; i < QUICK_MATCH_COMBATANTS; ++i)
                for (int k = i + 1; k < QUICK_MATCH_COMBATANTS; ++k)
                    Test_Check(a.characters[i] != a.characters[k], "four different characters");
        }
    }
}

static void refusals(void) {
    MoTechRng random;
    QuickMatchChoices choices;
    CL_QuickMatchSetup setup = {.arena = 419};
    int last = 7;
    motech_rng_seed(&random, 1, 0);
    QuickMatch_Defaults(&choices);
    arenas = 3;
    Test_Check(!QuickMatch_Roll(nullptr, &last, &choices, arena_count, &setup) &&
                   !QuickMatch_Roll(&random, nullptr, &choices, arena_count, &setup) &&
                   !QuickMatch_Roll(&random, &last, nullptr, arena_count, &setup) &&
                   !QuickMatch_Roll(&random, &last, &choices, nullptr, &setup) &&
                   !QuickMatch_Roll(&random, &last, &choices, arena_count, nullptr),
               "a missing argument draws nothing");
    choices.skill = QUICK_MATCH_SKILL_MAX + 1;
    Test_Check(!QuickMatch_Roll(&random, &last, &choices, arena_count, &setup), "a skill above the ranks");
    choices.skill = QUICK_MATCH_SKILL_MIN - 1;
    Test_Check(!QuickMatch_Roll(&random, &last, &choices, arena_count, &setup), "a skill below the ranks");
    QuickMatch_Defaults(&choices);
    arenas = 0;
    Test_Check(!QuickMatch_Roll(&random, &last, &choices, arena_count, &setup), "an empty list");
    arenas = INT_MIN;
    Test_Check(!QuickMatch_Roll(&random, &last, &choices, arena_count, &setup), "a negative list");
    Test_Check(last == 7 && setup.arena == 419, "a refusal touches nothing");

    static const char *const bad[] = {"", "5", "-1", "+1", " 1", "1 ", "99999999999999999999"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!QuickMatch_FromText(&choices, bad[i]) && choices.skill == 2, "a bad skill text");
    Test_Check(!QuickMatch_FromText(nullptr, "1") && !QuickMatch_FromText(&choices, nullptr), "missing arguments");
}

static void weights(void) {
    int even[QUICK_MATCH_CHARACTERS], split[QUICK_MATCH_CHARACTERS];
    QuickMatch_CharacterWeights(even, nullptr);
    QuickMatch_CharacterWeights(split, melee_only);
    for (int i = 0; i < QUICK_MATCH_CHARACTERS; ++i) {
        Test_Check(even[i] == QUICK_MATCH_WEIGHT_FULL, "no reader, one weight");
        Test_Check(split[i] == (melee_only(QuickMatch_Characters[i]) ? QUICK_MATCH_WEIGHT_MELEE_ONLY
                                                                      : QUICK_MATCH_WEIGHT_FULL),
                   "melee only weighs less");
    }
}

static void intro_lines(void) {
    char mode[NATIVE_QUICK_INTRO_LINE_CAPACITY], desc[NATIVE_QUICK_INTRO_LINE_CAPACITY],
        limit[NATIVE_QUICK_INTRO_LINE_CAPACITY];
    CL_QuickMatchSetup setup = {.kind = QUICK_MATCH_KIND_INDIVIDUAL, .frag_limit = INT_MAX, .minutes = INT_MAX};
    Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit) &&
                   strcmp(limit, "2147483647 FRAGS OR 2147483647 MIN") == 0,
               "the longest limit fits the line");
    Test_Check(!QuickMatch_FormatIntroLines(&setup, mode, 4, desc, sizeof desc, limit, sizeof limit) &&
                   !QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, 4, limit, sizeof limit) &&
                   !QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, 4),
               "a cut line is refused");
    setup.kind = 37;
    Test_Check(!QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit),
               "an unknown kind");
}

static void shuffle(void) {
    CL_QuickMatchSetup first, next;
    char mode[NATIVE_QUICK_INTRO_LINE_CAPACITY], desc[NATIVE_QUICK_INTRO_LINE_CAPACITY],
        limit[NATIVE_QUICK_INTRO_LINE_CAPACITY];
    int humans = 0;
    Com_RngReseed(984);
    arenas = 37;
    CL_QuickMatch_ClearIntroOverlay();
    Test_Check(!CL_QuickMatch_Shuffle(&next, arena_count, &humans), "no running match, no shuffle");
    Test_Check(!CL_QuickMatch_Roll(nullptr, arena_count) && !CL_QuickMatch_Roll(&first, nullptr), "missing arguments");
    Test_Check(CL_QuickMatch_Roll(&first, arena_count), "a running match");
    CL_QuickMatch_NoteHumans(0);
    Test_Check(CL_QuickMatch_Humans() == 0 && CL_QuickMatch_Shuffle(&next, arena_count, &humans) && humans == 0 &&
                   next.bots == QUICK_MATCH_COMBATANTS,
               "bots alone stay alone");
    CL_QuickMatch_NoteHumans(3);
    CL_QuickMatch_NoteHumans(-1);
    CL_QuickMatch_NoteHumans(5);
    Test_Check(!CL_QuickMatch_Shuffle(nullptr, arena_count, &humans) && !CL_QuickMatch_Shuffle(&next, arena_count, nullptr),
               "missing arguments");
    Test_Check(CL_QuickMatch_Shuffle(&next, arena_count, &humans) && humans == 3 && next.bots == 1,
               "the humans stay and bots take the rest");
    Test_Check((next.kind != first.kind || next.arena != first.arena) &&
                   memcmp(next.characters, first.characters, sizeof next.characters) != 0,
               "another map and other characters");
    Test_Check(CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, NATIVE_QUICK_INTRO_LINE_CAPACITY), "the overlay");
    Test_Check(!CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, -1) &&
                   !CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, 1),
               "no room, no overlay");
    arenas = 0;
    Test_Check(!CL_QuickMatch_Shuffle(&next, arena_count, &humans), "an empty list refuses the shuffle");
    CL_QuickMatch_ClearIntroOverlay();
    Test_Check(!CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, NATIVE_QUICK_INTRO_LINE_CAPACITY), "cleared");
}

/* One frame per 1/hz seconds: the launch comes once, on the first frame at or past 15 seconds. */
static void countdown_at(long long hz) {
    char label[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY];
    const long long base = 419;
    long long frame = 0;
    int step = CL_QUICK_COUNTDOWN_RUNNING, seconds = CL_QUICK_NEXT_GAME_SECONDS;
    now_ms = base;
    CL_QuickMatch_StartNextGameCountdown();
    while (step == CL_QUICK_COUNTDOWN_RUNNING) {
        now_ms = base + frame * 1000 / hz;
        step = CL_QuickMatch_NextGameStep(label, (int)sizeof label);
        const long long left = 15000 - (now_ms - base);
        const int expected = left <= 0 ? 0 : (int)((left + 999) / 1000);
        char wanted[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY];
        (void)snprintf(wanted, sizeof wanted, "NEXT GAME (%d)", expected);
        Test_Check(strcmp(label, wanted) == 0 && expected <= seconds, "the label counts whole seconds down");
        seconds = expected;
        ++frame;
    }
    Test_Check(step == CL_QUICK_COUNTDOWN_LAUNCH && seconds == 0 && now_ms - base >= 15000 &&
                   (frame - 2) * 1000 / hz < 15000,
               "the launch is the first frame at 15 seconds");
    Test_Check(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_IDLE, "it launches once");
}

static void countdown(void) {
    char label[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY];
    CL_QuickMatch_SetClock(test_clock);
    countdown_at(984);
    countdown_at(37);
    CL_QuickMatch_StartNextGameCountdown();
    Test_Check(CL_QuickMatch_NextGameStep(nullptr, (int)sizeof label) == CL_QUICK_COUNTDOWN_IDLE &&
                   CL_QuickMatch_NextGameStep(label, (int)sizeof label - 1) == CL_QUICK_COUNTDOWN_IDLE &&
                   CL_QuickMatch_NextGameStep(label, -1) == CL_QUICK_COUNTDOWN_IDLE,
               "no label, no step");
    now_ms -= 20000;
    Test_Check(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_RUNNING &&
                   strcmp(label, "NEXT GAME (15)") == 0,
               "a clock that steps back shows no more than 15");
    CL_QuickMatch_StopNextGameCountdown();
    Test_Check(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_IDLE, "stopped");
    CL_QuickMatch_SetClock(nullptr);
    CL_QuickMatch_StartNextGameCountdown();
    Test_Check(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_RUNNING &&
                   strcmp(label, "NEXT GAME (15)") == 0,
               "the host clock starts the count at 15");
    CL_QuickMatch_StopNextGameCountdown();
}

int main(void) {
    any_arena_count();
    refusals();
    weights();
    intro_lines();
    shuffle();
    countdown();
    return 0;
}
