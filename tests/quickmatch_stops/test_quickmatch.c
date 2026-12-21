/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Quickmatch's range checks stop with a name instead of clamping, and the weapon id range is named once. */
#include "PORT/QUICKMATCH.H"
#include "client/cl_quick_match.h"
#include <assert.h>
#include <string.h>

/** Gives every match type three arenas. */
static int three_arenas(int kind)
{
    (void)kind;
    return 3;
}

/** Gives every match type no arena. */
static int no_arenas(int kind)
{
    (void)kind;
    return 0;
}

/** Checks the rule table, the cvar text stops and the seeded roll of the native Quickmatch draw. */
static void check_roll(void)
{
    QuickMatchChoices choices;
    QuickMatchRandom random;
    CL_QuickMatchSetup setup;

    QuickMatch_Defaults(&choices);
    assert(choices.skill == 2);
    /* A cvar text outside 0 to 4, or none, is refused and leaves the choices as they were. */
    assert(!QuickMatch_FromText(&choices, "5") && choices.skill == 2);
    assert(!QuickMatch_FromText(&choices, nullptr) && choices.skill == 2);
    assert(!QuickMatch_FromText(&choices, "2x") && choices.skill == 2);
    assert(QuickMatch_FromText(&choices, "4") && choices.skill == 4);

    /* Each draw seats one human and three bots from four different characters on a listed arena. */
    QuickMatchRandom_Seed(&random, 7);
    for (int draw = 0; draw < 64; ++draw) {
        assert(QuickMatch_Roll(&random, &choices, three_arenas, &setup));
        assert(setup.bots == QUICK_MATCH_BOTS && setup.skill == 4);
        assert(setup.arena >= 1 && setup.arena <= 3);
        assert(setup.kind == QUICK_MATCH_KIND_INDIVIDUAL || setup.kind == QUICK_MATCH_KIND_FRAG_TAG);
        for (int a = 0; a < QUICK_MATCH_COMBATANTS; ++a)
            for (int b = a + 1; b < QUICK_MATCH_COMBATANTS; ++b) assert(setup.characters[a] != setup.characters[b]);
    }
    /* An empty arena list refuses the draw. */
    assert(!QuickMatch_Roll(&random, &choices, no_arenas, &setup));
}

static int stops;
static const char *last_stop;

long long dbg_boot_missing(const char *symbol)
{
    ++stops;
    last_stop = symbol;
    return 0;
}

int main(void)
{
    /* Human counts 1 to 4 pass, anything else is a named stop and no match. */
    for (int humans = 1; humans <= QUICKMATCH_PLAYERS; ++humans) assert(Quickmatch_HumansOrStop(humans) == humans);
    assert(stops == 0);
    assert(Quickmatch_HumansOrStop(0) == 0 && stops == 1 && strstr(last_stop, "human count") != NULL);
    assert(Quickmatch_HumansOrStop(7) == 0 && stops == 2);

    /* Bot counts 0 to 3 pass. */
    for (int bots = 0; bots < QUICKMATCH_PLAYERS; ++bots) assert(Quickmatch_BotsOrStop(bots) == bots);
    assert(stops == 2);
    assert(Quickmatch_BotsOrStop(QUICKMATCH_PLAYERS) == -1 && stops == 3);

    /* Tiers 0 to 2 pass, a tier outside is a named stop and not tier 0. */
    for (int tier = 0; tier < QUICKMATCH_DIFFICULTY_TIERS; ++tier) assert(Quickmatch_TierOrStop(tier) == tier);
    assert(stops == 3);
    assert(Quickmatch_TierOrStop(3) == -1 && Quickmatch_TierOrStop(-1) == -1 && stops == 5);

    /* A model slot id names a weapon flag only inside the weapon id range. */
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE - 1) == -1);
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE) == 0);
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE + WEAPON_COUNT - 1) == WEAPON_COUNT - 1);
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE + WEAPON_COUNT) == -1);
    check_roll();
    return 0;
}
