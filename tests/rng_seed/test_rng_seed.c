/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The match seed: one seed repeats the draws of the Shared stream and the Quickmatch setup, another
 * seed differs. */
#include "client/cl_quick_match.h"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <string.h>

enum { DRAWS = 1000, SEED = 7 };

static int arena_count(int kind) {
    (void)kind;
    return 12;
}

static void roll(CL_QuickMatchSetup *setup) {
    QuickMatchChoices choices;
    int last_arena = 0;
    QuickMatch_Defaults(&choices);
    memset(setup, 0, sizeof *setup);
    Test_Check(QuickMatch_Roll(Com_RngLocal(COM_RNG_QUICKMATCH), &last_arena, &choices, arena_count,
                               setup),
               "a setup is drawn");
}

static int same_setup(const CL_QuickMatchSetup *a, const CL_QuickMatchSetup *b) {
    return a->kind == b->kind && a->arena == b->arena && a->minutes == b->minutes &&
           a->frag_limit == b->frag_limit && a->tag_limit == b->tag_limit && a->bots == b->bots &&
           a->skill == b->skill && !memcmp(a->characters, b->characters, sizeof a->characters) &&
           !memcmp(a->racks, b->racks, sizeof a->racks) &&
           !memcmp(a->weapons, b->weapons, sizeof a->weapons) && !strcmp(a->rule, b->rule);
}

/* Reseeds, then fills draws from the Shared stream and setup from the Quickmatch generator. */
static void run_seed(uint64_t seed, uint32_t draws[DRAWS], CL_QuickMatchSetup *setup) {
    Com_RngReseed(seed);
    for (int i = 0; i < DRAWS; ++i)
        draws[i] = motech_rng_next_u32(Com_RngSharedAuthority());
    roll(setup);
}

int main(void) {
    static uint32_t first[DRAWS], again[DRAWS], other[DRAWS], high[DRAWS];
    CL_QuickMatchSetup first_setup, again_setup, other_setup, high_setup;

    run_seed(SEED, first, &first_setup);
    run_seed(SEED, again, &again_setup);
    Test_Check(!memcmp(first, again, sizeof first), "one seed repeats its draws");
    Test_Check(same_setup(&first_setup, &again_setup), "one seed draws one setup");

    run_seed(SEED + 1, other, &other_setup);
    Test_Check(memcmp(first, other, sizeof first) != 0, "another seed draws differently");
    Test_Check(!same_setup(&first_setup, &other_setup), "another seed draws another setup");

    run_seed(SEED + (UINT64_C(1) << 32U), high, &high_setup);
    Test_Check(memcmp(first, high, sizeof first) != 0, "the high half of a seed counts");
    return 0;
}
