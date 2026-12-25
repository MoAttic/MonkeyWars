/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Four to eight bots of mixed tiers compete for the items of one arena, and a new round starts
 * clean. */
#include "arena.h"

#include <stdlib.h>

/**
 * Runs the arena checks.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    Level *level = malloc(sizeof *level);
    Test_Check(level != 0, "the level is allocated");

    int beaten = 0;
    for (int bots = 4; bots <= MAX_BOTS; bots++) {
        const ArenaInput input = {.seed = 11, .bots = bots, .tierShift = 0, .rate = 60};
        const ArenaResult first = arena_run(level, input, 0xA5);

        Test_Check(first.healthTaken > 0 && first.ammoTaken > 0, "bots take health and ammunition");
        int takers = 0;
        for (int i = 0; i < bots; i++)
            takers += first.takenByBot[i] > 0;
        Test_Check(takers >= 2, "more than one bot gets items");
        beaten += first.beaten;

        /* Another round in between, then the same round again in the same memory. */
        ArenaInput other = input;
        other.seed = 12;
        (void)arena_run(level, other, 0x5A);
        const ArenaResult again = arena_run(level, input, 0xA5);
        Test_Check(again.digest == first.digest, "a new round carries nothing over from the last");
        Test_Check(again.healthTaken == first.healthTaken && again.ammoTaken == first.ammoTaken &&
                       again.deaths == first.deaths && again.beaten == first.beaten,
                   "and counts the same");
    }
    Test_Check(beaten > 0, "a bot sometimes finds its item already taken");

    free(level);
    puts("ai bot arena: ok");
    return 0;
}
