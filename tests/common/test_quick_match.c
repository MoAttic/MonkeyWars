/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/client/cl_quick_match_cvars.h"
#include "../test_check.h"
#include <stdio.h>
#include <string.h>

static void load_archive(Com_Cvars *vars, const char *config) {
    while (*config) {
        Com_Command command;
        Test_Check(Com_ParseCommand(config, &command, &config) && command.argc == 3 &&
                       !strcmp(command.argv[0], "seta") && Com_CvarSet(vars, command.argv[1], command.argv[2]),
                   "reload the archived setting through the config parser");
        Com_CommandRelease(&command);
    }
}

/* The game's lists: 16 individual arenas and 6 frag tag arenas, entry 0 being the heading. */
static int fake_arena_count(int kind) {
    return kind == QUICK_MATCH_KIND_INDIVIDUAL ? 16 : kind == QUICK_MATCH_KIND_FRAG_TAG ? 6 : 0;
}

static int no_arenas(int kind) {
    (void)kind;
    return 0;
}

static int one_arena(int kind) {
    (void)kind;
    return 1;
}

/* The character data: ids 17 and 18 and 2 hold melee weapons alone, as the raptor does. */
static int fake_melee_only(int id) {
    return id == 2 || id == 17 || id == 18;
}

static int all_melee_only(int id) {
    (void)id;
    return 1;
}

static long long fake_now;
static long long fake_clock_ms(void) {
    return fake_now;
}

static int character_roster_index(int id) {
    int i;
    for (i = 0; i < QUICK_MATCH_CHARACTERS; ++i)
        if (QuickMatch_Characters[i] == id) return i;
    return -1;
}

static void check_setup(const NativeQuickMatchSetup *setup) {
    int i, j, rule = -1;
    for (i = 0; i < QUICK_MATCH_RULES; ++i)
        if (!strcmp(setup->rule, QuickMatch_Rules[i].label)) rule = i;
    Test_Check(rule >= 0, "the win condition is one of the fixed set");
    Test_Check(setup->kind == QuickMatch_Rules[rule].kind && setup->minutes == QuickMatch_Rules[rule].minutes &&
                   setup->frag_limit == QuickMatch_Rules[rule].frag_limit &&
                   setup->tag_limit == QuickMatch_Rules[rule].tag_limit,
               "the type and limits are the rule's");
    Test_Check(setup->arena >= 1 && setup->arena <= fake_arena_count(setup->kind), "the arena is inside its type's list");
    Test_Check(setup->bots == 3, "always three bots");
    for (i = 0; i < QUICK_MATCH_COMBATANTS; ++i) {
        Test_Check(character_roster_index(setup->characters[i]) >= 0,
                   "every combatant character is in the 17-character roster");
        for (j = i + 1; j < QUICK_MATCH_COMBATANTS; ++j)
            Test_Check(setup->characters[i] != setup->characters[j], "all four combatants have distinct characters");
    }
    for (i = 0; i < NATIVE_QUICK_WEAPON_BYTES; ++i) Test_Check(setup->weapons[i] == 1, "every weapon switch is on");
}

int main(void) {
    QuickMatchChoices choices, again;
    Com_Cvars vars = {0};
    char archive[1024];

    QuickMatch_Defaults(&choices);
    Test_Check(choices.skill == 2, "the default skill is the middle rank");

    Test_Check(register_quick_match(&vars), "register the quick match cvar");
    load_quick_match(&vars, &choices);
    Test_Check(choices.skill == 2, "a fresh cvar loads as the default");
    Test_Check(Com_CvarSet(&vars, quick_skill_cvar, "4"), "a valid skill is accepted");
    load_quick_match(&vars, &choices);
    Test_Check(choices.skill == 4, "a valid skill loads");
    Test_Check(!Com_CvarSet(&vars, quick_skill_cvar, "5") && !Com_CvarSet(&vars, quick_skill_cvar, "-1") &&
                   !Com_CvarSet(&vars, quick_skill_cvar, "two") && !Com_CvarSet(&vars, quick_skill_cvar, ""),
               "out of range and malformed skills are refused");
    load_quick_match(&vars, &choices);
    Test_Check(choices.skill == 4, "a refused skill leaves the remembered one");

    Test_Check(Com_CvarWriteArchive(&vars, archive, sizeof archive) > 0 && strstr(archive, "g_quickSkill") &&
                   !strstr(archive, "g_quickArena") && !strstr(archive, "g_quickBots") &&
                   !strstr(archive, "g_quickMinutes"),
               "only the skill is archived");
    {
        Com_Cvars next = {0};
        Test_Check(register_quick_match(&next), "register on the next run");
        load_archive(&next, archive);
        load_quick_match(&next, &again);
        Test_Check(again.skill == 4, "the next run remembers the skill");
    }
    QuickMatch_FromText(&choices, "x");
    Test_Check(choices.skill == 2, "a bad text falls back to the default");
    QuickMatch_FromText(&choices, NULL);
    Test_Check(choices.skill == 2, "a missing text uses the default");

    /* The fixed set holds the ten approved discrete presets: Blood Lust 10/15/20 frags + 3/5/10 minutes and
     * Frag Tag 5/10 tags + 5/10 minutes. */
    {
        static const struct {
            int kind;
            int minutes;
            int frag_limit;
            int tag_limit;
        } expected[10] = {
            {QUICK_MATCH_KIND_INDIVIDUAL, 0, 10, 0}, {QUICK_MATCH_KIND_INDIVIDUAL, 0, 15, 0},
            {QUICK_MATCH_KIND_INDIVIDUAL, 0, 20, 0}, {QUICK_MATCH_KIND_INDIVIDUAL, 3, 0, 0},
            {QUICK_MATCH_KIND_INDIVIDUAL, 5, 0, 0},  {QUICK_MATCH_KIND_INDIVIDUAL, 10, 0, 0},
            {QUICK_MATCH_KIND_FRAG_TAG, 0, 0, 5},    {QUICK_MATCH_KIND_FRAG_TAG, 0, 0, 10},
            {QUICK_MATCH_KIND_FRAG_TAG, 5, 0, 0},    {QUICK_MATCH_KIND_FRAG_TAG, 10, 0, 0},
        };
        int i, j;
        int ind_weight = -1, tag_weight = -1;
        int ind_total = 0, tag_total = 0;
        Test_Check(QUICK_MATCH_RULES == 10, "ten approved discrete presets");
        for (i = 0; i < QUICK_MATCH_RULES; ++i) {
            const QuickMatchRule *rule = &QuickMatch_Rules[i];
            Test_Check(rule->kind == QUICK_MATCH_KIND_INDIVIDUAL || rule->kind == QUICK_MATCH_KIND_FRAG_TAG,
                       "a rule is an individual or a frag tag match");
            Test_Check(rule->minutes > 0 || rule->frag_limit > 0 || rule->tag_limit > 0, "a rule always ends the match");
            Test_Check(rule->kind == QUICK_MATCH_KIND_INDIVIDUAL ? rule->tag_limit == 0 : rule->frag_limit == 0,
                       "a rule sets only the limit its type uses");
            Test_Check(rule->weight > 0, "every preset carries a positive selection weight");
            if (rule->kind == QUICK_MATCH_KIND_INDIVIDUAL) {
                if (ind_weight < 0) ind_weight = rule->weight;
                Test_Check(rule->weight == ind_weight, "all Blood Lust presets share equal weight");
                ind_total += rule->weight;
            } else {
                if (tag_weight < 0) tag_weight = rule->weight;
                Test_Check(rule->weight == tag_weight, "all Frag Tag presets share equal weight");
                tag_total += rule->weight;
            }
        }
        Test_Check(ind_weight > tag_weight, "each Blood Lust preset outweighs each Frag Tag preset");
        Test_Check(ind_total == 36 && tag_total == 4,
                   "Quickmatch weights Blood Lust to 90 percent and Frag Tag to 10 percent");
        for (i = 0; i < 10; ++i) {
            int found = 0;
            for (j = 0; j < QUICK_MATCH_RULES; ++j) {
                const QuickMatchRule *rule = &QuickMatch_Rules[j];
                if (rule->kind == expected[i].kind && rule->minutes == expected[i].minutes &&
                    rule->frag_limit == expected[i].frag_limit && rule->tag_limit == expected[i].tag_limit) {
                    found = 1;
                }
            }
            Test_Check(found, "every approved discrete preset is present in QuickMatch_Rules");
        }
        Test_Check(QUICK_MATCH_CHARACTERS == 17, "seventeen playable characters in the roster");
        for (i = 0; i < QUICK_MATCH_CHARACTERS; ++i) {
            for (j = i + 1; j < QUICK_MATCH_CHARACTERS; ++j) {
                Test_Check(QuickMatch_Characters[i] != QuickMatch_Characters[j],
                           "character roster entries are distinct");
            }
        }
    }

    /* The same seed draws the same matches. */
    {
        QuickMatchRandom first, second, third;
        NativeQuickMatchSetup a, b, c;
        int i, kinds[4] = {0}, rules_seen[QUICK_MATCH_RULES] = {0}, arena_seen[17] = {0};
        int frag_tag_arena_seen[7] = {0}, char_seen[QUICK_MATCH_CHARACTERS] = {0};
        int human_char_seen[QUICK_MATCH_CHARACTERS] = {0};
        QuickMatchRandom_Seed(&first, 12345);
        QuickMatchRandom_Seed(&second, 12345);
        QuickMatchRandom_Seed(&third, 99);
        for (i = 0; i < 600; ++i) {
            int r, s;
            Test_Check(QuickMatch_Roll(&first, &choices, fake_arena_count, &a) &&
                           QuickMatch_Roll(&second, &choices, fake_arena_count, &b) &&
                           QuickMatch_Roll(&third, &choices, fake_arena_count, &c),
                       "a roll succeeds");
            Test_Check(!memcmp(&a, &b, sizeof a), "the same seed repeats the match");
            check_setup(&a);
            check_setup(&c);
            Test_Check(a.skill == choices.skill, "the bots take the remembered skill");
            kinds[a.kind]++;
            for (r = 0; r < QUICK_MATCH_RULES; ++r) rules_seen[r] += !strcmp(a.rule, QuickMatch_Rules[r].label);
            if (a.kind == QUICK_MATCH_KIND_INDIVIDUAL) arena_seen[a.arena]++;
            if (a.kind == QUICK_MATCH_KIND_FRAG_TAG) frag_tag_arena_seen[a.arena]++;
            human_char_seen[character_roster_index(a.characters[0])]++;
            for (s = 0; s < QUICK_MATCH_COMBATANTS; ++s) char_seen[character_roster_index(a.characters[s])]++;
        }
        Test_Check(kinds[QUICK_MATCH_KIND_INDIVIDUAL] > 0 && kinds[QUICK_MATCH_KIND_FRAG_TAG] > 0,
                   "both match types are drawn");
        for (i = 0; i < QUICK_MATCH_RULES; ++i) Test_Check(rules_seen[i] > 0, "every rule is drawn");
        for (i = 1; i <= 16; ++i) Test_Check(arena_seen[i] > 0, "every individual arena is drawn");
        for (i = 1; i <= 6; ++i) Test_Check(frag_tag_arena_seen[i] > 0, "every frag tag arena is drawn");
        Test_Check(arena_seen[0] == 0 && frag_tag_arena_seen[0] == 0, "the list heading is never drawn");
        for (i = 0; i < QUICK_MATCH_CHARACTERS; ++i) {
            Test_Check(char_seen[i] > 0, "every one of the 17 characters is drawn across combatants");
            Test_Check(human_char_seen[i] > 0, "every one of the 17 characters is drawn for the human slot");
        }
    }

    /* Deterministic weighted distribution: Frag Tag (Monkey Tag) appears rarely (~10 percent) while Blood Lust (~90
     * percent) and each mode's internal presets stay balanced. */
    {
        QuickMatchRandom random;
        NativeQuickMatchSetup setup;
        int kinds[4] = {0};
        int rules_seen[QUICK_MATCH_RULES] = {0};
        int i, r;
        QuickMatchRandom_Seed(&random, 20261214u);
        for (i = 0; i < 10000; ++i) {
            Test_Check(QuickMatch_Roll(&random, &choices, fake_arena_count, &setup), "weighted roll succeeds");
            check_setup(&setup);
            kinds[setup.kind]++;
            for (r = 0; r < QUICK_MATCH_RULES; ++r) rules_seen[r] += !strcmp(setup.rule, QuickMatch_Rules[r].label);
        }
        Test_Check(kinds[QUICK_MATCH_KIND_FRAG_TAG] >= 850 && kinds[QUICK_MATCH_KIND_FRAG_TAG] <= 1150,
                   "Frag Tag appears rarely near 10 percent across 10000 rolls");
        Test_Check(kinds[QUICK_MATCH_KIND_INDIVIDUAL] >= 8850 && kinds[QUICK_MATCH_KIND_INDIVIDUAL] <= 9150,
                   "Blood Lust makes up near 90 percent across 10000 rolls");
        Test_Check(kinds[QUICK_MATCH_KIND_INDIVIDUAL] + kinds[QUICK_MATCH_KIND_FRAG_TAG] == 10000,
                   "every roll selects an enabled Quickmatch mode");
        for (r = 0; r < QUICK_MATCH_RULES; ++r) {
            if (QuickMatch_Rules[r].kind == QUICK_MATCH_KIND_INDIVIDUAL) {
                Test_Check(rules_seen[r] >= 1350 && rules_seen[r] <= 1650,
                           "every Blood Lust preset is balanced near 15 percent");
            } else {
                Test_Check(rules_seen[r] >= 180 && rules_seen[r] <= 320,
                           "every Frag Tag preset is balanced near 2.5 percent");
            }
        }
    }

    /* Across multiple independent seeds, NativeQuickMatch_Roll keeps Frag Tag uncommon (~10 percent). */
    {
        static const uint32_t seeds[] = {1u, 42u, 12345u, 98765u, 20261214u};
        size_t s;
        for (s = 0; s < sizeof seeds / sizeof *seeds; ++s) {
            NativeQuickMatchSetup setup;
            int frag_tags = 0;
            int i;
            NativeQuickMatch_SetSeed(seeds[s]);
            for (i = 0; i < 2000; ++i) {
                Test_Check(NativeQuickMatch_Roll(&setup, fake_arena_count) == 1, "seeded NativeQuickMatch_Roll passes");
                if (setup.kind == QUICK_MATCH_KIND_FRAG_TAG) ++frag_tags;
            }
            Test_Check(frag_tags >= 140 && frag_tags <= 260,
                       "NativeQuickMatch_Roll keeps Frag Tag near 10 percent across seeds");
        }
    }

    /* Three starts in a row never repeat the previous arena across any seed. */
    {
        uint32_t seed;
        for (seed = 0; seed < 128; ++seed) {
            QuickMatchRandom random;
            NativeQuickMatchSetup s[3];
            QuickMatchRandom_Seed(&random, seed);
            Test_Check(QuickMatch_Roll(&random, &choices, fake_arena_count, &s[0]) &&
                           QuickMatch_Roll(&random, &choices, fake_arena_count, &s[1]) &&
                           QuickMatch_Roll(&random, &choices, fake_arena_count, &s[2]),
                       "three starts in a row");
            Test_Check(s[1].arena != s[0].arena && s[2].arena != s[1].arena,
                       "consecutive starts do not repeat the previous arena");
        }
    }

    {
        QuickMatchRandom random;
        NativeQuickMatchSetup setup;
        QuickMatchRandom_Seed(&random, 1);
        Test_Check(!QuickMatch_Roll(&random, &choices, no_arenas, &setup), "an empty arena list is refused");
        Test_Check(QuickMatch_Roll(&random, &choices, one_arena, &setup) && setup.arena == 1 &&
                       QuickMatch_Roll(&random, &choices, one_arena, &setup) && setup.arena == 1,
                   "a single-arena list still rolls cleanly");
        QuickMatchRandom_Seed(&random, 0);
        Test_Check(QuickMatchRandom_Below(&random, 10) < 10, "a zero seed still draws");
    }

    /* Melee only characters are drawn less often. The weight table is read from the character data through a reader (the
     * game reads each model's weapon slots), with no cap on how many may seat in one match. */
    {
        QuickMatchRandom random;
        NativeQuickMatchSetup setup;
        int weights[QUICK_MATCH_CHARACTERS];
        int plain_seats = 0, weighted_seats = 0, all_melee_ok = 1, i, s, seats = 0;
        QuickMatch_CharacterWeights(weights, NULL);
        for (i = 0; i < QUICK_MATCH_CHARACTERS; ++i)
            Test_Check(weights[i] == QUICK_MATCH_WEIGHT_FULL, "without character data every character weighs the same");
        QuickMatch_CharacterWeights(weights, fake_melee_only);
        for (i = 0; i < QUICK_MATCH_CHARACTERS; ++i)
            Test_Check(weights[i] == (fake_melee_only(QuickMatch_Characters[i]) ? QUICK_MATCH_WEIGHT_MELEE_ONLY
                                                                              : QUICK_MATCH_WEIGHT_FULL),
                       "the weight table follows the character data");
        Test_Check(QUICK_MATCH_WEIGHT_MELEE_ONLY > 0 && QUICK_MATCH_WEIGHT_MELEE_ONLY < QUICK_MATCH_WEIGHT_FULL,
                   "a melee only character keeps a positive weight below the full weight");

        NativeQuickMatch_SetCharacterData(NULL);
        QuickMatchRandom_Seed(&random, 20261218u);
        for (i = 0; i < 20000; ++i) {
            Test_Check(QuickMatch_Roll(&random, &choices, fake_arena_count, &setup), "an unweighted roll succeeds");
            for (s = 0; s < QUICK_MATCH_COMBATANTS; ++s) plain_seats += fake_melee_only(setup.characters[s]);
        }
        NativeQuickMatch_SetCharacterData(fake_melee_only);
        QuickMatchRandom_Seed(&random, 20261218u);
        for (i = 0; i < 20000; ++i) {
            Test_Check(QuickMatch_Roll(&random, &choices, fake_arena_count, &setup), "a weighted roll succeeds");
            check_setup(&setup);
            for (s = 0; s < QUICK_MATCH_COMBATANTS; ++s) {
                weighted_seats += fake_melee_only(setup.characters[s]);
                ++seats;
            }
        }
        /* 3 of 17 characters are melee only: about 17.6 percent of the seats unweighted, about 5 percent weighted. */
        Test_Check(plain_seats > 0 && weighted_seats > 0, "melee only characters are still drawn");
        Test_Check(plain_seats * 100 / seats >= 16 && plain_seats * 100 / seats <= 19,
                   "unweighted, melee only characters take about 17.6 percent of the seats");
        Test_Check(weighted_seats * 100 / seats >= 3 && weighted_seats * 100 / seats <= 7,
                   "weighted, melee only characters take about 5 percent of the seats");
        Test_Check(weighted_seats * 2 < plain_seats, "the weights cut the melee only rate to under half");

        /* No cap: when every character is melee only, four still seat and all four are melee only. */
        NativeQuickMatch_SetCharacterData(all_melee_only);
        QuickMatchRandom_Seed(&random, 7u);
        for (i = 0; i < 200; ++i) {
            Test_Check(QuickMatch_Roll(&random, &choices, fake_arena_count, &setup), "an all melee roster still rolls");
            check_setup(&setup);
            for (s = 0; s < QUICK_MATCH_COMBATANTS; ++s) all_melee_ok &= all_melee_only(setup.characters[s]);
        }
        Test_Check(all_melee_ok, "no fixed cap keeps a melee only character from seating");
        NativeQuickMatch_SetCharacterData(NULL);
    }

    /* Shuffle Match in Quickmatch redraws the whole setup and keeps the human player count. */
    {
        int humans, h, i, s;
        NativeQuickMatchSetup shuffled;
        NativeQuickMatch_ClearIntroOverlay();
        NativeQuickMatch_SetCharacterData(fake_melee_only);
        Test_Check(!NativeQuickMatch_Shuffle(&shuffled, fake_arena_count, &humans), "no Quickmatch match, no shuffle");
        for (h = 1; h <= QUICK_MATCH_COMBATANTS; ++h) {
            NativeQuickMatchSetup prev;
            int kinds[4] = {0}, arenas[32] = {0}, rules[QUICK_MATCH_RULES] = {0}, seen_char[19] = {0}, loadouts[16] = {0};
            int n_kinds = 0, n_arenas = 0, n_rules = 0, n_chars = 0, n_loadouts = 0, moved = 1, reseated = 1;
            Test_Check(NativeQuickMatch_Roll(&prev, fake_arena_count) == 1, "a Quickmatch match rolls");
            NativeQuickMatch_NoteHumans(h);
            for (i = 0; i < 300; ++i) {
                int sig = 0, r = -1;
                humans = -1;
                Test_Check(NativeQuickMatch_Shuffle(&shuffled, fake_arena_count, &humans) == 1,
                           "Shuffle Match draws a setup in a Quickmatch match");
                Test_Check(humans == h, "Shuffle Match keeps the human player count");
                Test_Check(shuffled.bots == QUICK_MATCH_COMBATANTS - h, "the bots fill every seat the humans leave");
                for (s = 0; s < NATIVE_QUICK_WEAPON_BYTES; ++s)
                    Test_Check(shuffled.weapons[s] == 1, "the shuffled loadout has every weapon switch on");
                for (s = 0; s < QUICK_MATCH_RULES; ++s)
                    if (!strcmp(shuffled.rule, QuickMatch_Rules[s].label)) r = s;
                Test_Check(r >= 0 && shuffled.kind == QuickMatch_Rules[r].kind && shuffled.arena >= 1 &&
                               shuffled.arena <= fake_arena_count(shuffled.kind),
                           "the shuffled mode and map come from the fixed set");
                moved &= shuffled.kind != prev.kind || shuffled.arena != prev.arena;
                reseated &= memcmp(shuffled.characters, prev.characters, sizeof prev.characters) != 0;
                for (s = 0; s < QUICK_MATCH_COMBATANTS; ++s) {
                    int t;
                    Test_Check(character_roster_index(shuffled.characters[s]) >= 0, "every shuffled combatant is on the roster");
                    for (t = s + 1; t < QUICK_MATCH_COMBATANTS; ++t)
                        Test_Check(shuffled.characters[s] != shuffled.characters[t], "shuffled combatants stay distinct");
                    sig = sig * 2 + fake_melee_only(shuffled.characters[s]);
                    if (!seen_char[shuffled.characters[s]]++) ++n_chars;
                }
                if (!kinds[shuffled.kind]++) ++n_kinds;
                if (!arenas[shuffled.arena]++) ++n_arenas;
                if (!rules[r]++) ++n_rules;
                if (!loadouts[sig]++) ++n_loadouts;
                prev = shuffled;
            }
            Test_Check(moved, "every shuffle moves to a different map or mode");
            Test_Check(reseated, "every shuffle seats a different set of characters");
            Test_Check(n_kinds == 2 && n_arenas >= 6 && n_rules >= 8 && n_chars >= 15 && n_loadouts >= 4,
                       "shuffles reach both modes, many maps, many characters and different loadouts");
        }
        NativeQuickMatch_ClearIntroOverlay();
        NativeQuickMatch_SetCharacterData(NULL);
    }

    /* The results screen counts NEXT GAME down from 15 to 0 and launches the next match once, at 0. */
    {
        char label[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY];
        int s, launches = 0;
        NativeQuickMatch_SetClock(fake_clock_ms);
        fake_now = 5000;
        Test_Check(NativeQuickMatch_NextGameStep(label, sizeof label) == NATIVE_QUICK_COUNTDOWN_IDLE,
                   "no countdown runs before the results screen starts one");
        NativeQuickMatch_StartNextGameCountdown();
        for (s = 15; s >= 1; --s) {
            char expected[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY];
            snprintf(expected, sizeof expected, "NEXT GAME (%d)", s);
            fake_now = 5000 + (15 - s) * 1000;
            Test_Check(NativeQuickMatch_NextGameStep(label, sizeof label) == NATIVE_QUICK_COUNTDOWN_RUNNING &&
                           !strcmp(label, expected),
                       "the label shows the whole seconds left and keeps running");
            fake_now += 999;
            Test_Check(NativeQuickMatch_NextGameStep(label, sizeof label) == NATIVE_QUICK_COUNTDOWN_RUNNING &&
                           !strcmp(label, expected),
                       "a second is not over until all of it has passed");
        }
        fake_now = 5000 + 15000;
        if (NativeQuickMatch_NextGameStep(label, sizeof label) == NATIVE_QUICK_COUNTDOWN_LAUNCH) ++launches;
        Test_Check(launches == 1 && !strcmp(label, "NEXT GAME (0)"), "at 0 the countdown launches the next match");
        fake_now += 60000;
        Test_Check(NativeQuickMatch_NextGameStep(label, sizeof label) == NATIVE_QUICK_COUNTDOWN_IDLE,
                   "the launch happens once and the countdown then stops");
        NativeQuickMatch_StartNextGameCountdown();
        NativeQuickMatch_StopNextGameCountdown();
        fake_now += 60000;
        Test_Check(NativeQuickMatch_NextGameStep(label, sizeof label) == NATIVE_QUICK_COUNTDOWN_IDLE,
                   "a stopped countdown never launches");
        NativeQuickMatch_StartNextGameCountdown();
        fake_now += 40000;
        Test_Check(NativeQuickMatch_NextGameStep(label, sizeof label) == NATIVE_QUICK_COUNTDOWN_LAUNCH,
                   "a long stall still launches at 0 and never goes below it");
        NativeQuickMatch_SetClock(NULL);
    }

    /* Intro fly-through three-line overlay formatting across all rules and modes. */
    {
        char mode[NATIVE_QUICK_INTRO_LINE_CAPACITY];
        char desc[NATIVE_QUICK_INTRO_LINE_CAPACITY];
        char limit[NATIVE_QUICK_INTRO_LINE_CAPACITY];
        NativeQuickMatchSetup setup;
        int i;

        for (i = 0; i < QUICK_MATCH_RULES; ++i) {
            memset(&setup, 0, sizeof setup);
            setup.kind = QuickMatch_Rules[i].kind;
            setup.minutes = QuickMatch_Rules[i].minutes;
            setup.frag_limit = QuickMatch_Rules[i].frag_limit;
            setup.tag_limit = QuickMatch_Rules[i].tag_limit;
            Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit),
                       "every fixed rule formats three intro lines");
            Test_Check(strlen(mode) > 0 && strlen(mode) < NATIVE_QUICK_INTRO_LINE_CAPACITY,
                       "mode line is non-empty and fits Shared_MenuContext.messages");
            Test_Check(strlen(desc) > 0 && strlen(desc) < NATIVE_QUICK_INTRO_LINE_CAPACITY,
                       "description line is non-empty and fits Shared_MenuContext.messages");
            Test_Check(strlen(limit) > 0 && strlen(limit) < NATIVE_QUICK_INTRO_LINE_CAPACITY,
                       "limit line is non-empty and fits Shared_MenuContext.messages");
        }

        memset(&setup, 0, sizeof setup);
        setup.kind = QUICK_MATCH_KIND_INDIVIDUAL;
        setup.frag_limit = 10;
        Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit) &&
                       !strcmp(mode, "BLOOD LUST") && !strcmp(desc, "FREE FOR ALL DEATHMATCH") &&
                       !strcmp(limit, "10 FRAG LIMIT"),
                   "individual frag limit formats mode, description and frag limit");

        memset(&setup, 0, sizeof setup);
        setup.kind = QUICK_MATCH_KIND_INDIVIDUAL;
        setup.minutes = 5;
        Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit) &&
                       !strcmp(mode, "BLOOD LUST") && !strcmp(limit, "5 MINUTE LIMIT"),
                   "individual time limit formats minute limit");

        memset(&setup, 0, sizeof setup);
        setup.kind = QUICK_MATCH_KIND_FRAG_TAG;
        setup.tag_limit = 10;
        Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit) &&
                       !strcmp(mode, "FRAG TAG") && !strcmp(desc, "HUNT THE MONKEY TO SCORE") &&
                       !strcmp(limit, "10 TAG LIMIT"),
                   "frag tag formats mode, monkey hunt description and tag limit");

        memset(&setup, 0, sizeof setup);
        setup.kind = QUICK_MATCH_KIND_INDIVIDUAL;
        setup.frag_limit = 15;
        setup.minutes = 5;
        Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit) &&
                       !strcmp(limit, "15 FRAGS OR 5 MIN"),
                   "combined frag and time limit formats both");

        memset(&setup, 0, sizeof setup);
        setup.kind = QUICK_MATCH_KIND_CTF;
        setup.minutes = 10;
        Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit) &&
                       !strcmp(mode, "CAPTURE THE FLAG") && !strcmp(desc, "CAPTURE THE ENEMY FLAG") &&
                       !strcmp(limit, "10 MINUTE LIMIT"),
                   "capture the flag formats cleanly");

        memset(&setup, 0, sizeof setup);
        setup.kind = QUICK_MATCH_KIND_TEAM;
        Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit) &&
                       !strcmp(mode, "TEAM BLOOD LUST") && !strcmp(desc, "TEAM DEATHMATCH") &&
                       !strcmp(limit, "NO LIMIT"),
                   "team blood lust with no limit formats fallback");

        setup.kind = 99;
        Test_Check(!QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit),
                   "unknown match kind is refused");
        Test_Check(!QuickMatch_FormatIntroLines(NULL, mode, sizeof mode, desc, sizeof desc, limit, sizeof limit),
                   "null setup is refused");
        setup.kind = QUICK_MATCH_KIND_INDIVIDUAL;
        Test_Check(!QuickMatch_FormatIntroLines(&setup, mode, 1, desc, sizeof desc, limit, sizeof limit),
                   "too-small output buffer is refused");

        /* The process generator repeats from a set seed. */
        {
            NativeQuickMatchSetup first, second, other;
            memset(&first, 0, sizeof first);
            memset(&second, 0, sizeof second);
            memset(&other, 0, sizeof other);
            NativeQuickMatch_SetSeed(42);
            Test_Check(NativeQuickMatch_Roll(&first, fake_arena_count) == 1, "a draw from the seed 42");
            NativeQuickMatch_SetSeed(42);
            Test_Check(NativeQuickMatch_Roll(&second, fake_arena_count) == 1, "the same draw from the seed 42 again");
            Test_Check(!memcmp(&first, &second, sizeof first), "one seed repeats the draw");
            NativeQuickMatch_SetSeed(43);
            Test_Check(NativeQuickMatch_Roll(&other, fake_arena_count) == 1, "a draw from the seed 43");
        }

        /* NativeQuickMatch overlay lifecycle: inactive before roll, active after roll, inactive after clear. */
        NativeQuickMatch_ClearIntroOverlay();
        Test_Check(!NativeQuickMatch_FormatIntroOverlay(mode, desc, limit, NATIVE_QUICK_INTRO_LINE_CAPACITY),
                   "intro overlay is inactive before a Quickmatch roll");
        Test_Check(NativeQuickMatch_Roll(&setup, fake_arena_count) == 1, "NativeQuickMatch_Roll activates overlay");
        Test_Check(NativeQuickMatch_FormatIntroOverlay(mode, desc, limit, NATIVE_QUICK_INTRO_LINE_CAPACITY) == 1 &&
                       strlen(mode) > 0 && strlen(desc) > 0 && strlen(limit) > 0,
                   "intro overlay formats three lines for the rolled Quickmatch match");
        NativeQuickMatch_ClearIntroOverlay();
        Test_Check(!NativeQuickMatch_FormatIntroOverlay(mode, desc, limit, NATIVE_QUICK_INTRO_LINE_CAPACITY),
                   "clear deactivates intro overlay for non-Quickmatch matches");
    }
    return 0;
}
