/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sim_arena.h"
#include "../test_check.h"
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

enum { PLAYERS = 32, TICKS = 3600, TRACE_SEED = 7, ARENA_SEED = 11, BUDGET = 32 };

/* The one hash every compiler, byte order and pointer width must reach after TICKS ticks of the trace. */
#define EXPECTED_FINAL_HASH UINT64_C(0x84d26488f8914252)

typedef struct {
    uint32_t players, trace_seed;
    const uint64_t *reference; /* hash after n ticks, or NULL while recording it */
    uint32_t bad;              /* ticks whose state differs from the reference */
} Match;

static void MatchCommand(void *context, uint64_t tick, void *command) {
    const Match *match = context;
    ArenaCommand *commands = command;
    for (uint32_t seat = 0; seat < match->players; ++seat)
        commands[seat] = Arena_TraceCommand(match->trace_seed, tick, seat);
}

static void MatchStep(void *context, uint64_t tick, const void *command, void *state) {
    Match *match = context;
    Arena_Step(state, command);
    if (match->reference && Arena_Hash(state) != match->reference[tick + 1])
        match->bad++;
}

static bool MatchOpen(Com_Sim *sim, Match *match, uint32_t num, uint32_t den, uint64_t *initial_hash) {
    ArenaState *initial = Arena_New(match->players, ARENA_SEED);
    if (!initial)
        return false;
    *initial_hash = Arena_Hash(initial);
    const Com_SimConfig config = {
        .rate_num = num,
        .rate_den = den,
        .budget = BUDGET,
        .state_size = Arena_StateSize(match->players),
        .command_size = match->players * sizeof(ArenaCommand),
        .command = MatchCommand,
        .step = MatchStep,
        .context = match,
    };
    const bool opened = Com_SimInit(sim, &config, initial);
    free(initial);
    return opened;
}

static uint64_t Jitter(uint64_t *seed) {
    *seed = Arena_Mix(*seed);
    return *seed;
}

/* The unit run checks the reference trace and one paced run: 60000/1001 Hz at 144 fps, jittered with stalls. --sweep
 * paces every rate, frame rate and mode (slice). */
int main(int argc, char **argv) {
    const bool sweep = argc > 1 && !strcmp(argv[1], "--sweep");
    Match match = {.players = PLAYERS, .trace_seed = TRACE_SEED};
    static uint64_t reference[TICKS + BUDGET + 1]; /* [n] is the state hash after n ticks */
    Com_Sim sim;
    uint64_t initial_hash = 0;

    Test_Check(MatchOpen(&sim, &match, 60, 1, &initial_hash), "open the reference run");
    reference[0] = initial_hash;
    for (uint32_t n = 1; n < TICKS + BUDGET + 1; ++n) {
        Com_SimStep(&sim);
        reference[n] = Arena_Hash(sim.current);
    }
    Test_Check(sim.tick == TICKS + BUDGET, "reference ran every tick");
    Com_SimClose(&sim);
    match.reference = reference;
    if (EXPECTED_FINAL_HASH == 0 || reference[TICKS] != EXPECTED_FINAL_HASH)
        printf("final hash after %d ticks: 0x%016" PRIx64 "\n", TICKS, reference[TICKS]);
    Test_Check(reference[TICKS] == EXPECTED_FINAL_HASH, "the state after the trace matches the recorded hash");

    static const struct {
        uint32_t num, den;
    } rates[] = {{60, 1}, {60000, 1001}};
    static const uint32_t fps[] = {24, 30, 60, 90, 120, 144, 240, 1000};
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        for (size_t f = 0; f < sizeof fps / sizeof *fps; ++f) {
            for (int mode = 0; mode < 3; ++mode) { /* even, jittered, jittered with 400 ms stalls */
                if (!sweep && !(r == 1 && fps[f] == 144 && mode == 2))
                    continue;
                Test_Check(MatchOpen(&sim, &match, rates[r].num, rates[r].den, &initial_hash), "open a paced run");
                match.bad = 0;
                uint64_t seed =((uint64_t)fps[f] << 8) | (uint64_t)mode;
                const uint64_t frame_ns = UINT64_C(1000000000) / fps[f];
                uint64_t frames = 0;
                while (sim.tick < TICKS) {
                    uint64_t elapsed = frame_ns;
                    if (mode >= 1)
                        elapsed = frame_ns / 2 + Jitter(&seed) % (frame_ns + 1);
                    if (mode == 2 && ++frames % 97 == 0)
                        elapsed += 400000000;
                    const uint64_t before = sim.tick;
                    const Com_SimFrame frame = Com_SimAdvance(&sim, elapsed);
                    Test_Check(sim.tick == before + frame.steps, "tick count follows the steps run");
                    Test_Check(frame.alpha >= 0.0 && frame.alpha < 1.0, "alpha is in [0, 1)");
                    Test_Check(Arena_Hash(sim.current) == reference[sim.tick], "every tick hash equals the trace");
                    Test_Check(Arena_Hash(sim.previous) == reference[sim.tick ? sim.tick - 1 : 0],
                               "previous state is one tick behind");
                }
                Test_Check(match.bad == 0, "no tick differs from the trace");
                Com_SimClose(&sim);
            }
        }
    }
    return 0;
}
