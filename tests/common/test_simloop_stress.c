/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "simloop_scene.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

/* The same uneven frame times run three ways: inline, smp MAILBOX and smp FIFO. Present runs on its own thread in the
 * smp runs and checks every packet. The simulation must reach the same tick and the
 * same state hash every way, because present never feeds back into it: threading changes which pictures are shown,
 * never what the simulation computes. */

enum { FRAMES = 20000 };

typedef struct {
    uint64_t ticks, hash, presented, published, dropped;
} Outcome;

static uint64_t next_duration(uint64_t *seed) {
    *seed = *seed * UINT64_C(6364136223846793005) + UINT64_C(1442695040888963407);
    /* 2 ms to 40 ms: render frames faster and slower than the 60 Hz tick, and the odd stall. */
    return 2000000 + (*seed >> 33) % 38000000;
}

static Outcome run(bool smp, R_FrameQueuePolicy policy) {
    SceneGame game;
    memset(&game, 0, sizeof game);
    uint64_t now = 0, seed = 12345;
    const SceneState initial = {0, COM_HASH_START};
    const Com_SimLoopConfig config = Scene_Config(&game, &now, &initial, smp, policy);
    Com_SimLoop *loop = Com_SimLoopStart(&config);
    Test_Check(loop != NULL && Com_SimLoopIsSmp(loop) == smp, "loop starts");
    for (int i = 0; i < FRAMES; ++i) {
        now += next_duration(&seed);
        (void)Com_SimLoopRunFrame(loop);
    }
    const SceneState state = *(const SceneState *)Com_SimLoopSim(loop)->current;
    const Com_SimLoopStats stats = Com_SimLoopStop(loop);
    Test_Check(stats.queue.presented == game.presented, "the final counters include the drain");
    Test_Check(game.wrong == 0, "every presented packet matches its tick");
    Test_Check(game.backwards == 0, "present never goes back in time");
    Test_Check(state.counter == Scene_CounterAt(stats.ticks), "the state follows the closed form");
    return (Outcome){stats.ticks, state.hash, game.presented, stats.queue.published, stats.queue.dropped};
}

int main(void) {
    const Outcome inline_run = run(false, R_FRAMEQUEUE_MAILBOX);
    const Outcome mailbox = run(true, R_FRAMEQUEUE_MAILBOX);
    const Outcome fifo = run(true, R_FRAMEQUEUE_FIFO);
    Test_Check(inline_run.presented == FRAMES && inline_run.dropped == 0, "inline presents every frame");
    Test_Check(mailbox.ticks == inline_run.ticks && mailbox.hash == inline_run.hash, "mailbox smp is deterministic");
    Test_Check(fifo.ticks == inline_run.ticks && fifo.hash == inline_run.hash, "fifo smp is deterministic");
    Test_Check(fifo.presented == FRAMES && fifo.dropped == 0, "fifo smp presents every frame");
    Test_Check(mailbox.presented + mailbox.dropped == mailbox.published, "mailbox accounts for every frame");
    return EXIT_SUCCESS;
}
