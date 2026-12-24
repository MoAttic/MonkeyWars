/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match seed: one seed gives the same values of both game generators and the same Quickmatch setup, and a seed of 0
 * writes no generator. */
#include "PORT/RUNNER_MATCH.H"
#include "client/cl_quick_match.h"
#include "test_check.h"

#include <string.h>

enum { DRAWS = 1000, SEED = 7 };

/* The generator words the game defines in its data unit (state.c). */
int g_primaryRandomSeed;
unsigned int g_secondaryRandomSeed;

int Graphu64_NextRandom(void);
int Graphu64_NextRandomValue(void);

static int arena_count(int kind)
{
    (void)kind;
    return 12;
}

static void roll(CL_QuickMatchSetup *setup)
{
    memset(setup, 0, sizeof *setup);
    Test_Check(CL_QuickMatch_Roll(setup, arena_count) == 1, "a setup is drawn");
}

static int same_setup(const CL_QuickMatchSetup *a, const CL_QuickMatchSetup *b)
{
    return a->kind == b->kind && a->arena == b->arena && a->minutes == b->minutes && a->frag_limit == b->frag_limit &&
           a->tag_limit == b->tag_limit && a->bots == b->bots && a->skill == b->skill &&
           !memcmp(a->characters, b->characters, sizeof a->characters) &&
           !memcmp(a->weapons, b->weapons, sizeof a->weapons) && !strcmp(a->rule, b->rule);
}

int main(void)
{
    static int first[DRAWS], second[DRAWS];
    Match_SeedGame(SEED);
    for (int i = 0; i < DRAWS; ++i) {
        first[i] = Graphu64_NextRandom();
        second[i] = Graphu64_NextRandomValue();
    }
    Match_SeedGame(SEED);
    for (int i = 0; i < DRAWS; ++i) {
        Test_Check(Graphu64_NextRandom() == first[i], "the first generator repeats");
        Test_Check(Graphu64_NextRandomValue() == second[i], "the second generator repeats");
    }

    Match_SeedGame(SEED + (UINT64_C(1) << 32));
    Test_Check(Graphu64_NextRandom() != first[0], "the high half of a seed counts");

    g_primaryRandomSeed = 0x1234;
    g_secondaryRandomSeed = 0x5678u;
    Match_SeedGame(0);
    Test_Check(g_primaryRandomSeed == 0x1234 && g_secondaryRandomSeed == 0x5678u, "a seed of 0 writes no game generator");

    CL_QuickMatchSetup once, again, next, unwritten;
    Match_SeedQuickmatch(SEED);
    roll(&once);
    roll(&next);
    Match_SeedQuickmatch(SEED);
    roll(&again);
    Test_Check(same_setup(&once, &again), "one seed draws one setup");

    Match_SeedQuickmatch(SEED);
    roll(&again);
    Match_SeedQuickmatch(0);
    roll(&unwritten);
    Test_Check(same_setup(&next, &unwritten), "a seed of 0 writes no Quickmatch generator");
    return 0;
}
