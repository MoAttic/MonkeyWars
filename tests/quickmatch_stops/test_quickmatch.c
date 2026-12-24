/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Quickmatch's range checks stop with a name instead of clamping, and the weapon id range is named once. */
#define _POSIX_C_SOURCE 200809L
#include "PORT/QUICKMATCH.H"
#include "client/cl_quick_match.h"
#include <assert.h>
#include <signal.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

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
    MoTechRng random;
    int last_arena = 0;
    CL_QuickMatchSetup setup;

    QuickMatch_Defaults(&choices);
    assert(choices.skill == 2);
    /* A cvar text outside 0 to 4, or none, is refused and leaves the choices as they were. */
    assert(!QuickMatch_FromText(&choices, "5") && choices.skill == 2);
    assert(!QuickMatch_FromText(&choices, nullptr) && choices.skill == 2);
    assert(!QuickMatch_FromText(&choices, "2x") && choices.skill == 2);
    assert(QuickMatch_FromText(&choices, "4") && choices.skill == 4);

    /* Each draw seats one human and three bots from four different characters on a listed arena. */
    motech_rng_seed(&random, 7, 0);
    for (int draw = 0; draw < 64; ++draw) {
        assert(QuickMatch_Roll(&random, &last_arena, &choices, three_arenas, &setup));
        assert(setup.bots == QUICK_MATCH_BOTS && setup.skill == 4);
        assert(setup.arena >= 1 && setup.arena <= 3);
        assert(setup.kind == QUICK_MATCH_KIND_INDIVIDUAL || setup.kind == QUICK_MATCH_KIND_FRAG_TAG);
        for (int a = 0; a < QUICK_MATCH_COMBATANTS; ++a)
            for (int b = a + 1; b < QUICK_MATCH_COMBATANTS; ++b) assert(setup.characters[a] != setup.characters[b]);
    }
    /* An empty arena list refuses the draw. */
    assert(!QuickMatch_Roll(&random, &last_arena, &choices, no_arenas, &setup));
}

static void expect_abort(void (*fn)(void))
{
    const pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        fn();
        _exit(0);
    }
    int status = 0;
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

static void stop_humans_zero(void) { (void)Quickmatch_HumansOrStop(0); }
static void stop_humans_seven(void) { (void)Quickmatch_HumansOrStop(7); }
static void stop_bots_four(void) { (void)Quickmatch_BotsOrStop(QUICKMATCH_PLAYERS); }
static void stop_tier_high(void) { (void)Quickmatch_TierOrStop(3); }
static void stop_tier_neg(void) { (void)Quickmatch_TierOrStop(-1); }

int main(void)
{
    /* Human counts 1 to 4 pass, anything else is a named stop and no match. */
    for (int humans = 1; humans <= QUICKMATCH_PLAYERS; ++humans) assert(Quickmatch_HumansOrStop(humans) == humans);
    expect_abort(stop_humans_zero);
    expect_abort(stop_humans_seven);

    /* Bot counts 0 to 3 pass. */
    for (int bots = 0; bots < QUICKMATCH_PLAYERS; ++bots) assert(Quickmatch_BotsOrStop(bots) == bots);
    expect_abort(stop_bots_four);

    /* Tiers 0 to 2 pass, a tier outside is a named stop and not tier 0. */
    for (int tier = 0; tier < QUICKMATCH_DIFFICULTY_TIERS; ++tier) assert(Quickmatch_TierOrStop(tier) == tier);
    expect_abort(stop_tier_high);
    expect_abort(stop_tier_neg);

    /* A model slot id names a weapon flag only inside the weapon id range. */
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE - 1) == -1);
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE) == 0);
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE + WEAPON_COUNT - 1) == WEAPON_COUNT - 1);
    assert(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE + WEAPON_COUNT) == -1);
    check_roll();
    return 0;
}
