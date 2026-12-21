/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sim_arena.h"
#include "qcommon/com_inputlatch.h"
#include "../test_check.h"
#include <stdio.h>
#include <string.h>

enum { PLAYERS = 32, TICKS = 3600, SLACK = 64, TRACE_SEED = 7, ARENA_SEED = 11, SAMPLE_NS = 4000000 };

/* The game's fold: the stick of the newest sample (the held one when there is none), every button any sample pressed. */
static void GameFold(void *context, const void *samples, size_t count, const void *held, void *command) {
    const uint32_t players = *(const uint32_t *)context;
    const ArenaCommand *from = samples, *before = held;
    ArenaCommand *to = command;
    for (uint32_t seat = 0; seat < players; ++seat) {
        if (!count) {
            to[seat] = before[seat];
            continue;
        }
        to[seat] = from[(count - 1) * players + seat];
        to[seat].buttons = 0;
        for (size_t s = 0; s < count; ++s)
            to[seat].buttons |= from[s * players + seat].buttons;
    }
}

/* The live match: the host samples at SAMPLE_NS apart, each frame polls whatever came due, and the simulation takes one
 * command per tick from the latch, which also puts it on the stream. A separate reference tracks what each command must
 * be from the samples alone. */
typedef struct {
    Com_InputLatch *latch;
    Com_CmdOut *out;
    uint32_t players;
    ArenaCommand ref_last[PLAYERS], ref_held[PLAYERS];
    uint32_t ref_or[PLAYERS];
    size_t ref_count;
    uint64_t *hashes;
    uint64_t fire_edges, bad;
} Live;

static void LiveCommand(void *context, uint64_t tick, void *command) {
    Live *live = context;
    Test_Check(Com_InputLatchFeed(live->latch, live->out, tick, command), "the latch makes the command of the tick");
    const ArenaCommand *made = command;
    for (uint32_t seat = 0; seat < live->players; ++seat) {
        ArenaCommand want = live->ref_count ? live->ref_last[seat] : live->ref_held[seat];
        if (live->ref_count)
            want.buttons = live->ref_or[seat];
        if (memcmp(&made[seat], &want, sizeof want))
            live->bad++;
        if (made[seat].buttons & ARENA_FIRE)
            live->fire_edges++;
        if (live->ref_count)
            live->ref_held[seat] = live->ref_last[seat];
        live->ref_or[seat] = 0;
    }
    live->ref_count = 0;
}

static void LiveStep(void *context, uint64_t tick, const void *command, void *state) {
    Live *live = context;
    Arena_Step(state, command);
    live->hashes[tick + 1] = Arena_Hash(state);
}

static void HostSample(Live *live, uint64_t index) {
    ArenaCommand sample[PLAYERS];
    for (uint32_t seat = 0; seat < live->players; ++seat)
        sample[seat] = Arena_TraceCommand(TRACE_SEED, index, seat);
    Test_Check(Com_InputLatchSample(live->latch, sample), "sample");
    for (uint32_t seat = 0; seat < live->players; ++seat) {
        live->ref_last[seat] = sample[seat];
        live->ref_or[seat] = (live->ref_count ? live->ref_or[seat] : 0) | sample[seat].buttons;
    }
    live->ref_count++;
}

static bool OpenSim(Com_Sim *sim, uint32_t players, Com_SimCommandFn command, Com_SimStepFn step, void *context) {
    ArenaState *initial = Arena_New(players, ARENA_SEED);
    if (!initial)
        return false;
    const Com_SimConfig config = {.rate_num = 60, .rate_den = 1, .budget = 32, .state_size = Arena_StateSize(players),
                                  .command_size = players * sizeof(ArenaCommand), .command = command, .step = step,
                                  .context = context};
    const bool opened = Com_SimInit(sim, &config, initial);
    free(initial);
    return opened;
}

/* The replay's command source: the stream the live run recorded, read back in tick order. */
typedef struct {
    Com_CmdIn *in;
    uint64_t *hashes;
    uint64_t bad;
} Replay;

static void ReplayCommand(void *context, uint64_t tick, void *command) {
    Replay *replay = context;
    (void)tick;
    Test_Check(Com_CmdInPop(replay->in, command), "the stream holds the command of every tick");
}

static void ReplayStep(void *context, uint64_t tick, const void *command, void *state) {
    Replay *replay = context;
    Arena_Step(state, command);
    if (replay->hashes[tick + 1] != Arena_Hash(state))
        replay->bad++;
}

static uint64_t Jitter(uint64_t *seed) {
    *seed = Arena_Mix(*seed);
    return *seed;
}

static uint64_t RunLive(uint32_t fps, int mode, uint64_t *hashes) {
    uint32_t players = PLAYERS;
    Com_InputLatch latch;
    Com_CmdOut out;
    Test_Check(Com_InputLatchInit(&latch, PLAYERS * sizeof(ArenaCommand), GameFold, &players, 0), "latch init");
    Test_Check(Com_CmdOutInit(&out, PLAYERS * sizeof(ArenaCommand), 0), "out init");
    static Live live;
    live = (Live){.latch = &latch, .out = &out, .players = PLAYERS, .hashes = hashes};
    Com_Sim sim;
    Test_Check(OpenSim(&sim, PLAYERS, LiveCommand, LiveStep, &live), "open the live sim");
    hashes[0] = 0;
    uint64_t seed = ((uint64_t)fps << 8) | (uint64_t)mode, wall = 0, next_sample = SAMPLE_NS, index = 0, frames = 0;
    const uint64_t frame_ns = UINT64_C(1000000000) / fps;
    while (sim.tick < TICKS) {
        uint64_t elapsed = frame_ns;
        if (mode >= 1)
            elapsed = frame_ns / 2 + Jitter(&seed) % (frame_ns + 1);
        if (mode == 2 && ++frames % 97 == 0)
            elapsed += 400000000;
        wall += elapsed;
        while (next_sample <= wall) { /* the host events that came due since the last poll */
            HostSample(&live, index++);
            next_sample += SAMPLE_NS;
        }
        (void)Com_SimAdvance(&sim, elapsed);
    }
    Test_Check(live.bad == 0, "every command is what its samples make it");
    Test_Check(live.fire_edges > 0, "the run pressed buttons");

    /* Replay the recorded stream in a fresh sim and compare the state of every tick. */
    Com_CmdIn in;
    const size_t size = Com_CmdOutPacketSize(&out);
    uint8_t *packet = malloc(size);
    Test_Check(packet && Com_CmdOutWrite(&out, packet, size) == size, "write the stream");
    Test_Check(Com_CmdInInit(&in, PLAYERS * sizeof(ArenaCommand), (uint64_t)out.count + 1, 0), "in init");
    Test_Check(Com_CmdInRead(&in, packet, size), "read the stream");
    free(packet);
    Replay replay = {.in = &in, .hashes = hashes};
    Com_Sim again;
    Test_Check(OpenSim(&again, PLAYERS, ReplayCommand, ReplayStep, &replay), "open the replay sim");
    const uint64_t ticks = sim.tick;
    for (uint64_t t = 0; t < ticks; ++t)
        Com_SimStep(&again);
    Test_Check(replay.bad == 0, "the replay reaches the live state on every tick");
    Test_Check(Arena_Hash(again.current) == Arena_Hash(sim.current), "same final state");
    const uint64_t final = Arena_Hash(sim.current);
    Com_SimClose(&again);
    Com_SimClose(&sim);
    Com_CmdInClose(&in);
    Com_CmdOutClose(&out);
    Com_InputLatchClose(&latch);
    return final;
}

/* The unit run replays one live run: 144 fps, jittered with stalls. --sweep replays every rate and mode (slice). */
static void TestLiveRunsReplay(bool sweep) {
    static const uint32_t fps[] = {24, 30, 60, 144, 240, 1000};
    static uint64_t hashes[TICKS + SLACK];
    uint64_t first = 0, differ = 0, runs = 0;
    if (!sweep) {
        (void)RunLive(144, 2, hashes);
        printf("inputlatch: one live run replayed exactly (--sweep replays every rate and mode)\n");
        return;
    }
    for (size_t f = 0; f < sizeof fps / sizeof *fps; ++f)
        for (int mode = 0; mode < 3; ++mode) {
            const uint64_t final = RunLive(fps[f], mode, hashes);
            if (!runs++)
                first = final;
            else if (final != first)
                differ++;
        }
    printf("inputlatch: %llu live runs replayed exactly, %llu of them reached a different final state than the first (input is sampled at the host's own rate)\n",
           (unsigned long long)runs, (unsigned long long)differ);
    Test_Check(differ > 0, "the host rate changes what was played, so each run replays its own stream and not a shared one");
}

static void TestEdges(void) {
    uint8_t sample[4] = {1, 2, 3, 4}, command[4];
    Com_InputLatch latch;
    Test_Check(!Com_InputLatchInit(&latch, 0, NULL, NULL, 0), "zero size refused");
    Test_Check(Com_InputLatchInit(&latch, 4, NULL, NULL, 10), "init");
    Test_Check(Com_InputLatchTake(&latch, 10, command) && !memcmp(command, (uint8_t[4]){0}, 4), "no sample yet: all zero held");
    Test_Check(!Com_InputLatchTake(&latch, 10, command) && !memcmp(command, (uint8_t[4]){0}, 4), "a tick is taken once");
    Test_Check(!Com_InputLatchTake(&latch, 12, command), "a skipped tick is refused");
    Test_Check(Com_InputLatchSample(&latch, sample), "sample");
    sample[0] = 9;
    Test_Check(Com_InputLatchSample(&latch, sample), "second sample");
    Test_Check(Com_InputLatchTake(&latch, 11, command) && command[0] == 9, "the default takes the last sample");
    Test_Check(Com_InputLatchTake(&latch, 12, command) && command[0] == 9, "with no new sample the state is held");
    /* No limit on the samples between two ticks. */
    for (uint32_t i = 0; i < 100000; ++i) {
        sample[1] = (uint8_t)i;
        Test_Check(Com_InputLatchSample(&latch, sample), "many samples");
    }
    Test_Check(latch.count == 100000 && Com_InputLatchTake(&latch, 13, command) && command[1] == (uint8_t)99999, "all kept");
    Test_Check(latch.count == 0, "the samples are spent");
    /* Feed leaves the latch alone when the stream refuses. */
    Com_CmdOut out;
    Test_Check(Com_CmdOutInit(&out, 4, 5), "out init");
    Test_Check(Com_InputLatchSample(&latch, sample), "sample");
    Test_Check(!Com_InputLatchFeed(&latch, &out, 14, command), "the stream wants tick 5, so the push is refused");
    Test_Check(latch.count == 1 && latch.next_tick == 14, "nothing was consumed");
    Com_CmdOutClose(&out);
    Test_Check(Com_CmdOutInit(&out, 4, 14), "out at the latch tick");
    Test_Check(!Com_InputLatchFeed(&latch, &out, 15, command), "a tick that is not the next is refused");
    Test_Check(Com_InputLatchFeed(&latch, &out, 14, NULL) && out.count == 1 && latch.next_tick == 15, "feed with no copy");
    Com_CmdOutClose(&out);
    Test_Check(Com_CmdOutInit(&out, 8, 15), "out of another size");
    Test_Check(!Com_InputLatchFeed(&latch, &out, 15, command), "a stream of another command size is refused");
    Com_CmdOutClose(&out);
    Com_InputLatchClose(&latch);
}

int main(int argc, char **argv) {
    TestEdges();
    TestLiveRunsReplay(argc > 1 && !strcmp(argv[1], "--sweep"));
    return 0;
}
