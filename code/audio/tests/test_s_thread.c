/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_thread.h"
#include "../test_check.h"
#include <string.h>

/* The ring's bounds and order, then the seam unthreaded (s_threaded 0): commands apply in post order before the period
 * mixes, a full ring refuses, oversized payloads are refused, and the counters add up. A short threaded run proves the
 * OS thread mixes on its own and applies what was posted before the stop. */

typedef struct {
    uint32_t kinds[64];
    size_t applied;
    uint64_t mixes;
    size_t applied_at_mix[8];
} Mixer;

static void apply(void *context, const S_Command *command) {
    Mixer *mixer = context;
    if (mixer->applied < 64)
        mixer->kinds[mixer->applied] = command->kind;
    mixer->applied++;
}

static void mix(void *context, uint64_t period) {
    Mixer *mixer = context;
    if (period < 8)
        mixer->applied_at_mix[period] = mixer->applied;
    mixer->mixes++;
}

int main(void) {
    S_CommandRing ring;
    Test_Check(S_CommandRingInit(&ring, 3) && S_CommandRingCapacity(&ring) == 4, "capacity rounds up");
    S_Command command = {0}, out;
    Test_Check(!S_CommandRingPop(&ring, &out), "an empty ring pops nothing");
    for (uint32_t i = 0; i < 4; ++i) {
        command.kind = i;
        Test_Check(S_CommandRingPush(&ring, &command), "push up to capacity");
    }
    Test_Check(!S_CommandRingPush(&ring, &command) && S_CommandRingCount(&ring) == 4, "a full ring refuses");
    for (uint32_t i = 0; i < 4; ++i)
        Test_Check(S_CommandRingPop(&ring, &out) && out.kind == i, "pop in push order");
    for (uint32_t i = 0; i < 10; ++i) {
        command.kind = 100 + i;
        Test_Check(S_CommandRingPush(&ring, &command) && S_CommandRingPop(&ring, &out) && out.kind == 100 + i,
                   "the indices wrap");
    }
    S_CommandRingFree(&ring);

    Mixer mixer;
    memset(&mixer, 0, sizeof mixer);
    S_ThreadConfig config = {apply, mix, &mixer, 1000000, 8, false};
    Test_Check(S_ThreadStart(NULL) == NULL, "a config is needed");
    S_ThreadConfig bad = config;
    bad.mix = NULL;
    Test_Check(S_ThreadStart(&bad) == NULL, "a mixer is needed");
    bad = config;
    bad.period_ns = 999999;
    Test_Check(S_ThreadStart(&bad) == NULL, "a period under 1 ms is refused");

    S_Thread *thread = S_ThreadStart(&config);
    Test_Check(thread && !S_ThreadIsThreaded(thread), "unthreaded seam");
    const uint32_t volume = 77;
    Test_Check(S_ThreadPostData(thread, 1, 10, &volume, sizeof volume), "post a payload");
    Test_Check(S_ThreadPostData(thread, 2, 10, NULL, 0), "post with no payload");
    unsigned char big[S_COMMAND_PAYLOAD + 1] = {0};
    Test_Check(!S_ThreadPostData(thread, 3, 10, big, sizeof big), "an oversized payload is refused");
    Test_Check(!S_ThreadPostData(thread, 3, 10, NULL, 4), "a payload size needs bytes");
    Test_Check(mixer.applied == 0, "nothing applies before the audio side runs");
    S_ThreadPump(thread);
    Test_Check(mixer.applied == 2 && mixer.kinds[0] == 1 && mixer.kinds[1] == 2 && mixer.applied_at_mix[0] == 2,
               "commands apply in order before the period mixes");
    for (uint32_t i = 0; i < 8; ++i)
        Test_Check(S_ThreadPostData(thread, 10 + i, 11, NULL, 0), "fill the ring");
    Test_Check(!S_ThreadPostData(thread, 99, 11, NULL, 0), "a full ring refuses and never blocks");
    S_ThreadPump(thread);
    S_ThreadPump(thread);
    S_ThreadStats stats = S_ThreadGetStats(thread);
    Test_Check(stats.posted == 10 && stats.refused == 1 && stats.applied == 10 && stats.periods == 3 &&
                   mixer.mixes == 3,
               "unthreaded counters");
    S_ThreadStop(thread);
    S_ThreadStop(NULL);

    memset(&mixer, 0, sizeof mixer);
    config.threaded = true;
    config.command_capacity = 0;
    thread = S_ThreadStart(&config);
    Test_Check(thread && S_ThreadIsThreaded(thread), "threaded seam");
    for (uint32_t i = 0; i < 16; ++i)
        Test_Check(S_ThreadPostData(thread, i, 0, NULL, 0), "threaded post");
    S_ThreadPump(thread); /* a no-op with a thread */
    while (S_ThreadGetStats(thread).periods < 3) {
    }
    S_ThreadStop(thread);
    Test_Check(mixer.applied == 16 && mixer.mixes >= 3, "the OS thread applies and mixes on its own");
    for (uint32_t i = 0; i < 16; ++i)
        Test_Check(mixer.kinds[i] == i, "threaded order holds");
    return 0;
}
