/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sim_arena.h"
#include "qcommon/com_rollback.h"
#include "../test_check.h"
#include <stdio.h>

enum { PLAYERS = 32, TICKS = 3600, TRACE_SEED = 7, ARENA_SEED = 11, DEPTH = 16, LATE = 8, EVERY = 50 };

/* A match whose seat `late_seat` is only predicted (its last known command repeated) from tick `from` until the true
 * commands are `known`. */
typedef struct {
    uint32_t players;
    bool known;
    uint64_t from;
    uint32_t late_seat;
} Match;

static void MatchCommand(void *context, uint64_t tick, void *command) {
    const Match *match = context;
    ArenaCommand *commands = command;
    for (uint32_t seat = 0; seat < match->players; ++seat) {
        const bool predicted = !match->known && seat == match->late_seat && tick >= match->from && match->from;
        commands[seat] = Arena_TraceCommand(TRACE_SEED, predicted ? match->from - 1 : tick, seat);
    }
}

static void MatchStep(void *context, uint64_t tick, const void *command, void *state) {
    (void)context;
    (void)tick;
    Arena_Step(state, command);
}

static bool Open(Com_Sim *sim, Match *match) {
    ArenaState *initial = Arena_New(match->players, ARENA_SEED);
    if (!initial)
        return false;
    const Com_SimConfig config = {
        .rate_num = 60,
        .rate_den = 1,
        .budget = 32,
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

/* The hash of every tick of a run that always had the true commands. */
static void Truth(uint64_t *hashes) {
    Match match = {.players = PLAYERS, .known = true};
    Com_Sim sim;
    Test_Check(Open(&sim, &match), "open the truth run");
    hashes[0] = Arena_Hash(sim.current);
    for (uint32_t n = 1; n <= TICKS; ++n) {
        Com_SimStep(&sim);
        hashes[n] = Arena_Hash(sim.current);
    }
    Com_SimClose(&sim);
}

static void TestRollbackReachesTruth(const uint64_t *truth) {
    Match match = {.players = PLAYERS};
    Com_Sim sim;
    Com_Rollback rb;
    Test_Check(Open(&sim, &match), "open");
    Test_Check(Com_RollbackInit(&rb, &sim, DEPTH), "rollback init");
    uint32_t rollbacks = 0, differed = 0;
    while (sim.tick < TICKS) {
        if (sim.tick % EVERY == EVERY - 1 && sim.tick + 1 + LATE <= TICKS) {
            /* A seat's commands for the next LATE ticks are predicted, the run goes on, then the truth arrives. */
            match.known = false;
            match.from = sim.tick + 1;
            match.late_seat = (uint32_t)(sim.tick % PLAYERS);
            const uint64_t from = match.from;
            for (int i = 0; i < LATE; ++i)
                Com_RollbackStep(&rb);
            if (Arena_Hash(sim.current) != truth[sim.tick])
                differed++;
            match.known = true;
            Test_Check(Com_RollbackRestore(&rb, from), "the late tick is still held");
            Test_Check(sim.tick == from, "the sim is back at the late tick");
            Test_Check(Arena_Hash(sim.current) == truth[from], "restored state is the truth before the tick");
            Test_Check(Arena_Hash(sim.previous) == truth[from - 1], "previous is one tick behind");
            Test_Check(Com_RollbackResim(&rb, from + LATE) == LATE, "replayed the late ticks");
            Test_Check(Arena_Hash(sim.current) == truth[sim.tick], "the replay reaches the truth");
            rollbacks++;
        } else {
            Com_RollbackStep(&rb);
            Test_Check(Arena_Hash(sim.current) == truth[sim.tick], "steady stepping is the truth");
        }
    }
    Test_Check(rollbacks == TICKS / EVERY - 1, "every window that fits was rolled back");
    Test_Check(sim.tick == TICKS && Arena_Hash(sim.current) == truth[TICKS], "the run ends at the truth");
    Test_Check(differed > rollbacks / 2, "most predictions were wrong, so the rollbacks mattered");
    printf("rollback: %u rollbacks of %d ticks, %u predictions differed, final hash equals the truth\n", rollbacks, LATE,
           differed);
    Com_RollbackClose(&rb);
    Com_SimClose(&sim);
}

static void TestEdges(const uint64_t *truth) {
    Match match = {.players = PLAYERS, .known = true};
    Com_Sim sim;
    Com_Rollback rb;
    Test_Check(Open(&sim, &match), "open");
    Test_Check(!Com_RollbackInit(&rb, &sim, 0), "zero depth refused");
    Test_Check(Com_RollbackInit(&rb, &sim, 4), "init with depth 4");
    Test_Check(Com_RollbackHas(&rb, 0), "the start is held");
    for (int i = 0; i < 10; ++i)
        Com_RollbackStep(&rb);
    Test_Check(!Com_RollbackHas(&rb, 5), "old states fall out of the ring");
    Test_Check(!Com_RollbackRestore(&rb, 5) && sim.tick == 10, "restore past the depth changes nothing");
    Test_Check(!Com_RollbackRestore(&rb, 11), "restore of a tick not reached is refused");
    Test_Check(Com_RollbackRestore(&rb, 8) && sim.tick == 8, "restore within the depth");
    Test_Check(!Com_RollbackHas(&rb, 9) && !Com_RollbackHas(&rb, 10), "later states are dropped");
    Test_Check(Com_RollbackHas(&rb, 7), "earlier states stay");
    Test_Check(Com_RollbackRestore(&rb, 8) && Arena_Hash(sim.current) == truth[8], "restore to the same tick again");
    Test_Check(Com_RollbackResim(&rb, 8) == 0 && Com_RollbackResim(&rb, 3) == 0, "no replay for a target not ahead");
    Test_Check(Com_RollbackResim(&rb, 12) == 4 && Arena_Hash(sim.current) == truth[12], "replay forward");
    Com_RollbackClose(&rb);
    /* A history started mid run holds only the state it started at, so the previous state is that same state. */
    Test_Check(Com_RollbackInit(&rb, &sim, 4), "init mid run");
    Test_Check(Com_RollbackRestore(&rb, sim.tick), "restore to the tick it was started at");
    Com_RollbackClose(&rb);
    Com_SimClose(&sim);
}

int main(void) {
    static uint64_t truth[TICKS + 1];
    Truth(truth);
    TestRollbackReachesTruth(truth);
    TestEdges(truth);
    return 0;
}
