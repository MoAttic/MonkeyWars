/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Arena rounds on memory poisoned two ways give the same digest at every tick rate, and other
 * inputs give others. */
#include "arena.h"

#include <stdlib.h>

/**
 * Runs the determinism matrix.
 *
 * @return 0 when every check holds.
 */
int main(void) {
    static const int rates[] = {37, 60, 144, 984};
    static const ArenaInput inputs[] = {{.seed = 1, .bots = 4, .tierShift = 0},
                                        {.seed = 2, .bots = 4, .tierShift = 0},
                                        {.seed = 1, .bots = 4, .tierShift = 1},
                                        {.seed = 1, .bots = 6, .tierShift = 0}};
    enum { RATES = sizeof rates / sizeof rates[0], INPUTS = sizeof inputs / sizeof inputs[0] };
    uint64_t digests[RATES * INPUTS];
    int count = 0;

    Level *first = malloc(sizeof *first);
    Level *second = malloc(sizeof *second);
    Test_Check(first != 0 && second != 0, "the levels are allocated");

    for (int rate = 0; rate < RATES; rate++) {
        for (int i = 0; i < INPUTS; i++) {
            ArenaInput input = inputs[i];
            input.rate = rates[rate];
            const ArenaResult low = arena_run(first, input, 0xA5);
            const ArenaResult high = arena_run(second, input, 0x5A);
            Test_Check(low.digest == high.digest, "the poison byte changes nothing");
            for (int other = 0; other < count; other++)
                Test_Check(digests[other] != low.digest, "each input has its own digest");
            digests[count++] = low.digest;
        }
    }

    free(first);
    free(second);
    puts("ai determinism: ok");
    return 0;
}
