/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Quickmatch draw on arena lists of any length, its refusals and its repeatability, the even spread and the change of
 * the drawn loadouts, the pack fighters beside those of the cartridge, the pause menu shuffle, the intro lines, and the NEXT GAME countdown stepped at odd frame rates from an injected clock. */
#include "client/cl_quick_match.h"
#include "qcommon/com_format.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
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
           memcmp(a->racks, b->racks, sizeof a->racks) == 0 &&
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
                for (int k = i + 1; k < QUICK_MATCH_COMBATANTS && k / QUICK_MATCH_CHARACTERS == i / QUICK_MATCH_CHARACTERS; ++k)
                    Test_Check(a.characters[i] != a.characters[k], "no character comes again before all of them came");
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

/* Frag Tag has the levels 30 to 32, and Blood Lust those, first to last, behind 30 others. So one level has two numbers. */
static int listed_count(int kind) {
    return kind == QUICK_MATCH_KIND_FRAG_TAG ? 3 : 33;
}
static int listed_level(int kind, int arena) {
    return kind == QUICK_MATCH_KIND_FRAG_TAG ? 29 + arena : 33 - arena;
}

/* No level comes twice in a row, over a change of the match type too, and a type numbers its arenas as it likes. */
static void no_level_twice(void) {
    const QuickMatchChoices choices = {.skill = 2};
    CL_QuickMatchSetup setup;
    MoTechRng random;
    bool seen[2][33] = {{false}};
    int last = 0, before = -1, changes = 0, kind = -1, different = 0;
    motech_rng_seed(&random, 5, 5);
    CL_QuickMatch_SetArenaLevels(listed_level);
    for (int i = 0; i < 20000; ++i) {
        Test_Check(QuickMatch_Roll(&random, &last, &choices, listed_count, &setup), "a draw");
        const int level = listed_level(setup.kind, setup.arena);
        Test_Check(level != before && last == level + 1, "another level than the one before");
        bool *const known = &seen[setup.kind == QUICK_MATCH_KIND_FRAG_TAG][level];
        different += !*known;
        *known = true;
        changes += kind >= 0 && setup.kind != kind;
        before = level;
        kind = setup.kind;
    }
    CL_QuickMatch_SetArenaLevels(nullptr);
    Test_Check(changes > 1000 && different == 33 + 3, "both match types come, and every level of each");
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

/* The five weapons of a loadout as one bit each, whichever key holds them. */
static unsigned rack_weapons(const int *rack) {
    unsigned weapons = 0;
    for (int i = 0; i < CL_QUICK_RACK_WEAPONS; ++i) {
        Test_Check(rack[i] >= 0 && rack[i] < CL_QUICK_RACK_POOL, "a weapon of the loadout page");
        Test_Check((weapons & 1u << (unsigned)rack[i]) == 0, "no weapon twice in a loadout");
        weapons |= 1u << (unsigned)rack[i];
    }
    return weapons;
}

/* Whether a count lies within five deviations of its share of the draws, in percent of the draws. */
static bool in_share(int seen, int draws, double percent) {
    const double share = percent / 100;
    const double off = seen - draws * share;
    return off * off < 25 * draws * share * (1 - share);
}

static int pack_weapons_open;
static int count_pack_weapons(void) {
    return pack_weapons_open;
}

/* Open pack weapons join the pool behind the 15 of the page, as likely as any other and never twice. Without them the draw of
 * a seed is the one it always was. */
static void packs_join_the_racks(void) {
    enum { ROLLS = 1250, PACKS = 85, POOL = CL_QUICK_RACK_POOL + PACKS };
    static int held[POOL];
    const QuickMatchChoices choices = {.skill = 2};
    CL_QuickMatchSetup before, after;
    MoTechRng random;
    int last = 0;
    arenas = 36;
    motech_rng_seed(&random, 9, 9);
    Test_Check(QuickMatch_Roll(&random, &last, &choices, arena_count, &before), "a draw without packs");
    CL_QuickMatch_SetPackWeapons(count_pack_weapons);
    motech_rng_seed(&random, 9, 9);
    last = 0;
    Test_Check(QuickMatch_Roll(&random, &last, &choices, arena_count, &after) && memcmp(before.racks, after.racks, sizeof before.racks) == 0,
               "no open pack weapon changes no draw");
    pack_weapons_open = PACKS;
    for (int roll = 0; roll < ROLLS; ++roll) {
        Test_Check(QuickMatch_Roll(&random, &last, &choices, arena_count, &after), "a draw with packs");
        for (int seat = 0; seat < QUICK_MATCH_COMBATANTS; ++seat) {
            for (int key = 0; key < CL_QUICK_RACK_WEAPONS; ++key) {
                const int weapon = after.racks[seat][key];
                Test_Check(weapon >= 0 && weapon < POOL, "a weapon of the pool");
                for (int other = 0; other < key; ++other)
                    Test_Check(after.racks[seat][other] != weapon, "no weapon twice in a loadout with packs");
                ++held[weapon];
            }
        }
    }
    for (int weapon = 0; weapon < POOL; ++weapon)
        Test_Check(in_share(held[weapon], ROLLS * QUICK_MATCH_COMBATANTS, 100.0 * CL_QUICK_RACK_WEAPONS / POOL), "every weapon comes up as often");
    CL_QuickMatch_SetPackWeapons(nullptr);
}

/* Every weapon is in a third of the loadouts and on each key in a fifteenth of them, the key in hand included. All 3003
 * sets of five come up evenly: chi squared has 3002 degrees with a deviation of 77.5, so 3470 is six deviations out. */
static void racks_are_even(void) {
    enum { ROLLS = 6250, RACKS = ROLLS * QUICK_MATCH_COMBATANTS, SETS = 3003 };
    static int seen[1u << (unsigned)CL_QUICK_RACK_POOL];
    int held[CL_QUICK_RACK_POOL] = {0}, keyed[CL_QUICK_RACK_WEAPONS][CL_QUICK_RACK_POOL] = {0};
    const QuickMatchChoices choices = {.skill = 2};
    const double expected = (double)RACKS / SETS;
    MoTechRng random;
    int last = 0, sets = 0;
    double spread = 0;
    arenas = 36;
    motech_rng_seed(&random, 5, 5);
    for (int roll = 0; roll < ROLLS; ++roll) {
        CL_QuickMatchSetup setup;
        Test_Check(QuickMatch_Roll(&random, &last, &choices, arena_count, &setup), "a draw");
        for (int seat = 0; seat < QUICK_MATCH_COMBATANTS; ++seat) {
            ++seen[rack_weapons(setup.racks[seat])];
            for (int key = 0; key < CL_QUICK_RACK_WEAPONS; ++key) {
                ++held[setup.racks[seat][key]];
                ++keyed[key][setup.racks[seat][key]];
            }
        }
    }
    for (int weapon = 0; weapon < CL_QUICK_RACK_POOL; ++weapon) {
        Test_Check(in_share(held[weapon], RACKS, 100.0 / 3), "every weapon is in a third of the loadouts");
        for (int key = 0; key < CL_QUICK_RACK_WEAPONS; ++key)
            Test_Check(in_share(keyed[key][weapon], RACKS, 100.0 / 15), "every weapon is on every key as often");
        printf("weapon %2d: in %.2f%% of the loadouts, in hand in %.2f%%\n", weapon, 100.0 * held[weapon] / RACKS,
               100.0 * keyed[0][weapon] / RACKS);
    }
    for (size_t set = 0; set < sizeof seen / sizeof seen[0]; ++set) {
        if (seen[set] == 0) continue;
        ++sets;
        spread += (seen[set] - expected) * (seen[set] - expected) / expected;
    }
    Test_Check(sets == SETS, "every set of five weapons is drawn");
    Test_Check(spread < 3470, "every set of five weapons is drawn as often as the others");
}

/* Match after match, no seat keeps its five weapons, by the next match or by the shuffle. */
static void racks_change(void) {
    enum { MATCHES = 1000 };
    CL_QuickMatchSetup before, now;
    int humans = 0;
    arenas = 36;
    Com_RngReseed(37);
    Test_Check(CL_QuickMatch_Roll(&before, arena_count), "the first match");
    for (int match = 0; match < MATCHES; ++match) {
        Test_Check(match % 2 ? CL_QuickMatch_Shuffle(&now, arena_count, &humans) : CL_QuickMatch_Roll(&now, arena_count),
                   "the next match");
        for (int seat = 0; seat < QUICK_MATCH_COMBATANTS; ++seat)
            Test_Check(rack_weapons(now.racks[seat]) != rack_weapons(before.racks[seat]), "a seat gets other weapons");
        before = now;
    }
}

enum { PACK_FIGHTERS = 5, PACK_BROKEN = 2, PACK_FIRST = 64 };
static int pack_fighters(void) { return PACK_FIGHTERS; }
static int pack_fighter(int place) {
    Test_Check(place >= 0 && place < PACK_FIGHTERS, "a place of the packs");
    return place == PACK_BROKEN ? -1 : PACK_FIRST + place;
}

/* 21 fighters of one weight share the seats in equal parts, and the one that did not load has none. */
static void pack_fighters_join(void) {
    enum { ROLLS = 525, POOL = QUICK_MATCH_CHARACTERS + PACK_FIGHTERS - 1, EACH = ROLLS * QUICK_MATCH_COMBATANTS / POOL };
    int seen[PACK_FIRST + PACK_FIGHTERS] = {0};
    const QuickMatchChoices choices = {.skill = 2};
    MoTechRng random;
    int last = 0;
    arenas = 36;
    motech_rng_seed(&random, 7, 7);
    CL_QuickMatch_SetPackFighters(pack_fighters, pack_fighter);
    for (int roll = 0; roll < ROLLS; ++roll) {
        CL_QuickMatchSetup setup;
        Test_Check(QuickMatch_Roll(&random, &last, &choices, arena_count, &setup), "a draw");
        for (int i = 0; i < QUICK_MATCH_COMBATANTS; ++i) {
            Test_Check(setup.characters[i] >= 0 && setup.characters[i] < PACK_FIRST + PACK_FIGHTERS, "a fighter");
            ++seen[setup.characters[i]];
            for (int k = i - i % POOL; k < i; ++k)
                Test_Check(setup.characters[i] != setup.characters[k], "no fighter again before all of them came");
        }
    }
    CL_QuickMatch_SetPackFighters(nullptr, nullptr);
    Test_Check(seen[PACK_FIRST + PACK_BROKEN] == 0, "a fighter that did not load is never drawn");
    for (int i = 0; i < QUICK_MATCH_CHARACTERS; ++i)
        Test_Check(abs(seen[QuickMatch_Characters[i]] - EACH) < EACH / 5, "every cartridge fighter in its share");
    for (int place = 0; place < PACK_FIGHTERS; ++place)
        Test_Check(place == PACK_BROKEN || abs(seen[PACK_FIRST + place] - EACH) < EACH / 5, "every pack fighter in its share");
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
    CL_QuickMatch_NoteFighters(0, CL_QUICK_COMBATANTS);
    Test_Check(CL_QuickMatch_Humans() == 0 && CL_QuickMatch_Shuffle(&next, arena_count, &humans) && humans == 0 &&
                   next.bots == QUICK_MATCH_COMBATANTS && CL_QuickMatch_Bots() == next.bots,
               "bots alone stay alone");
    CL_QuickMatch_NoteFighters(3, 5);
    CL_QuickMatch_NoteFighters(-1, 5);
    CL_QuickMatch_NoteFighters(5, -1);
    CL_QuickMatch_NoteFighters(5, CL_QUICK_COMBATANTS - 4);
    CL_QuickMatch_NoteFighters(CL_QUICK_COMBATANTS + 1, 0);
    Test_Check(!CL_QuickMatch_Shuffle(nullptr, arena_count, &humans) && !CL_QuickMatch_Shuffle(&next, arena_count, nullptr),
               "missing arguments");
    Test_Check(CL_QuickMatch_Shuffle(&next, arena_count, &humans) && humans == 3 && next.bots == 5,
               "the humans and the bots stay");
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

/* Demo arenas of four types: the levels of one type differ, and the lists of the types overlap as the game's do. */
static int demo_arenas(int kind) {
    static const int counts[] = {4, 6, 39, 36};
    return counts[kind];
}

static int demo_level(int kind, int arena) {
    Test_Check(arena >= 1 && arena <= demo_arenas(kind), "a listed arena");
    return kind * 4 * (kind < QUICK_MATCH_KIND_INDIVIDUAL) + arena - 1;
}

static bool same_demo(const CL_AttractDraw *a, const CL_AttractDraw *b) {
    return a->kind == b->kind && a->level == b->level && a->bots == b->bots && a->views == b->views &&
           memcmp(a->characters, b->characters, sizeof a->characters) == 0 &&
           memcmp(a->costumes, b->costumes, sizeof a->costumes) == 0 &&
           memcmp(a->weapons, b->weapons, sizeof a->weapons) == 0;
}

/* Demo after demo: the type, the level, every fighter and the weapons change, and every choice comes up. */
static void demos_vary(void) {
    enum { DEMOS = 4000 };
    CL_AttractDraw before, now;
    int kinds[4] = {0}, levels[4][39] = {{0}}, fighters[PACK_FIRST + PACK_FIGHTERS] = {0};
    int switches[CL_QUICK_WEAPON_BYTES] = {0}, bots[5] = {0}, views[3] = {0};
    CL_QuickMatch_SetPackFighters(pack_fighters, pack_fighter);
    for (int demo = 0; demo < DEMOS; ++demo) {
        Test_Check(CL_Attract_Roll(&now, 419, demo_arenas, demo_level), "a demo");
        Test_Check(now.kind >= QUICK_MATCH_KIND_CTF && now.kind <= QUICK_MATCH_KIND_TEAM, "a match type");
        const bool teams = now.kind == QUICK_MATCH_KIND_CTF || now.kind == QUICK_MATCH_KIND_TEAM;
        Test_Check(now.bots >= CL_ATTRACT_BOTS_MIN && now.bots <= CL_ATTRACT_BOTS_MAX && (!teams || now.bots == CL_ATTRACT_BOTS_MAX), "two bots or two a side");
        Test_Check(now.views >= 1 && now.views <= CL_ATTRACT_VIEWS_MAX, "one view or two");
        const int list_start = now.kind < QUICK_MATCH_KIND_INDIVIDUAL ? now.kind * 4 : 0;
        Test_Check(now.level >= list_start && now.level < list_start + demo_arenas(now.kind), "a level of the type");
        ++kinds[now.kind];
        ++levels[now.kind][now.level - list_start];
        ++bots[now.bots];
        ++views[now.views];
        int on = 0;
        for (int i = 0; i < CL_QUICK_WEAPON_BYTES; ++i) {
            Test_Check(now.weapons[i] <= 1, "a switch");
            on += now.weapons[i];
            switches[i] += now.weapons[i];
        }
        Test_Check(on >= CL_ATTRACT_WEAPONS_MIN, "guns to pick up");
        for (int i = 0; i < CL_ATTRACT_BOTS_MAX; ++i) {
            Test_Check(now.costumes[i] >= 0 && now.costumes[i] < CL_ATTRACT_COSTUMES, "a costume");
            Test_Check(now.characters[i] >= 0 && now.characters[i] != PACK_FIRST + PACK_BROKEN, "a fighter that loads");
            for (int k = 0; k < i; ++k) Test_Check(now.characters[i] != now.characters[k], "no fighter twice");
            if (i < now.bots) ++fighters[now.characters[i]];
        }
        if (demo > 0) {
            Test_Check(now.kind != before.kind, "another type than the demo before");
            Test_Check(now.level != before.level, "another level than the demo before");
            Test_Check(memcmp(now.weapons, before.weapons, sizeof now.weapons) != 0, "other weapons");
            for (int i = 0; i < now.bots; ++i)
                for (int k = 0; k < before.bots; ++k)
                    Test_Check(now.characters[i] != before.characters[k], "other fighters than the demo before");
        }
        before = now;
    }
    CL_QuickMatch_SetPackFighters(nullptr, nullptr);
    for (int kind = 0; kind < 4; ++kind) {
        Test_Check(kinds[kind] > DEMOS / 8, "every type comes up often");
        for (int arena = 0; arena < demo_arenas(kind); ++arena) Test_Check(levels[kind][arena] > 0, "every arena");
    }
    for (int i = 0; i < QUICK_MATCH_CHARACTERS; ++i) Test_Check(fighters[QuickMatch_Characters[i]] > 0, "every fighter");
    for (int place = 0; place < PACK_FIGHTERS; ++place)
        Test_Check((fighters[PACK_FIRST + place] > 0) == (place != PACK_BROKEN), "every pack fighter that loads");
    for (int i = 0; i < CL_QUICK_WEAPON_BYTES; ++i)
        Test_Check(switches[i] > 0 && switches[i] < DEMOS, "every switch is on in some demos and off in others");
    Test_Check(bots[2] > 0 && bots[3] > 0 && bots[4] > 0 && views[1] > 0 && views[2] > 0, "every seat count");
}

/* One seed gives one run of demos, whatever Quickmatch or a reseed of the game's layers did between them. */
static void demos_follow_the_seed(void) {
    enum { RUN = 64 };
    static CL_AttractDraw first[RUN], again[RUN], other[RUN];
    CL_QuickMatchSetup match;
    arenas = 36;
    for (int demo = 0; demo < RUN; ++demo) Test_Check(CL_Attract_Roll(&first[demo], 37, demo_arenas, demo_level), "a demo");
    for (int demo = 0; demo < RUN; ++demo) Test_Check(CL_Attract_Roll(&other[demo], 984, demo_arenas, demo_level), "a demo");
    for (int demo = 0; demo < RUN; ++demo) {
        Com_RngReseed(37);
        Test_Check(CL_QuickMatch_Roll(&match, arena_count), "a match between demos");
        Test_Check(CL_Attract_Roll(&again[demo], 37, demo_arenas, demo_level), "a demo");
    }
    int differ = 0;
    for (int demo = 0; demo < RUN; ++demo) {
        Test_Check(same_demo(&first[demo], &again[demo]), "one seed, one run of demos");
        differ += !same_demo(&first[demo], &other[demo]);
    }
    Test_Check(differ > RUN / 2, "another seed, another run");

    CL_AttractDraw draw = {.level = 419};
    arenas = 0;
    Test_Check(!CL_Attract_Roll(nullptr, 1, demo_arenas, demo_level) && !CL_Attract_Roll(&draw, 1, nullptr, demo_level) &&
                   !CL_Attract_Roll(&draw, 1, demo_arenas, nullptr) && !CL_Attract_Roll(&draw, 1, arena_count, demo_level) &&
                   draw.level == 419,
               "a missing argument or an empty list draws nothing");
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
        Com_Text(wanted, sizeof wanted, "NEXT GAME (%d)", expected);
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
    no_level_twice();
    racks_are_even();
    packs_join_the_racks();
    racks_change();
    pack_fighters_join();
    demos_vary();
    demos_follow_the_seed();
    intro_lines();
    shuffle();
    countdown();
    return 0;
}
