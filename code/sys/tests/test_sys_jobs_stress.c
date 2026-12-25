/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_jobs.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include <limits.h>
#include <stdatomic.h>
#include <stdlib.h>

/* Many producers flood a small bounded pool from their own threads, each with its own fence, while jobs spawn and wait
 * on children. Every job must run exactly once, every fence must end done, and the counters must add up, both after the
 * flood and the moment any single fence reads done. Run with the thread sanitizer this also proves the pool free of
 * data races. */

enum { PRODUCERS = 6, JOBS_PER_PRODUCER = 20000, SLOTS = PRODUCERS * JOBS_PER_PRODUCER, SPAWNERS = 64 };
enum { FENCE_ROUNDS = 20000 };

static _Atomic uint8_t hits[SLOTS];
static _Atomic int spawned;

typedef struct {
    Sys_Jobs *jobs;
    int producer;
    int fallback;
} Producer;

typedef struct {
    Sys_Jobs *jobs;
} Spawner;

static void mark_slot(void *context) {
    const uintptr_t slot = (uintptr_t)context;
    atomic_fetch_add_explicit(&hits[slot], 1, memory_order_relaxed);
}

static void count_spawn(void *context) {
    (void)context;
    atomic_fetch_add_explicit(&spawned, 1, memory_order_relaxed);
}

static void spawn_and_wait(void *context) {
    Spawner *spawner = context;
    Sys_JobFence children = {0};
    for (int i = 0; i < 16; ++i)
        Sys_JobsSubmitOrRun(spawner->jobs, count_spawn, NULL, &children);
    Sys_JobsWait(spawner->jobs, &children);
}

static int produce(void *context) {
    Producer *producer = context;
    Sys_JobFence fence = {0};
    for (int i = 0; i < JOBS_PER_PRODUCER; ++i) {
        const uintptr_t slot = (uintptr_t)producer->producer * JOBS_PER_PRODUCER + (uintptr_t)i;
        if (!Sys_JobsSubmit(producer->jobs, mark_slot, (void *)slot, &fence)) {
            producer->fallback++;
            mark_slot((void *)slot);
        }
    }
    Sys_JobsWait(producer->jobs, &fence);
    return Sys_JobFenceDone(&fence) ? 0 : 1;
}

/* Spins on the fence without helping, so a worker finishes each job and the read lands right behind its decrement. */
static void check_counters_follow_fence(Sys_Jobs *jobs) {
    for (int i = 0; i < FENCE_ROUNDS; ++i) {
        Sys_JobFence fence = {0};
        Test_Check(Sys_JobsSubmit(jobs, count_spawn, NULL, &fence), "an idle pool takes a job");
        while (!Sys_JobFenceDone(&fence)) {
        }
        const Sys_JobsStats stats = Sys_JobsGetStats(jobs);
        Test_Check(stats.completed == stats.submitted, "a done fence means its job is counted");
    }
}

int main(void) {
    Test_Check(Sys_JobsResolveWorkers(INT_MAX, 1) == SYS_JOBS_MAX_WORKERS, "a huge request is capped");
    Test_Check(Sys_JobsResolveWorkers(INT_MIN, 0) == 1, "an automatic size on no processor is one worker");
    Test_Check(Sys_JobsCreate(1, SIZE_MAX) == NULL, "a ring that cannot be sized is refused");
    Sys_Jobs *jobs =Sys_JobsCreate(Sys_JobsResolveWorkers(4, Sys_CpuCount()), 64);
    Test_Check(jobs != NULL, "pool starts");

    Spawner spawner = {jobs};
    Sys_JobFence spawners = {0};
    for (int i = 0; i < SPAWNERS; ++i)
        Sys_JobsSubmitOrRun(jobs, spawn_and_wait, &spawner, &spawners);

    Producer producers[PRODUCERS];
    Sys_Thread *threads[PRODUCERS];
    for (int p = 0; p < PRODUCERS; ++p) {
        producers[p] = (Producer){jobs, p, 0};
        threads[p] = Sys_ThreadStart("producer", produce, &producers[p]);
        Test_Check(threads[p] != NULL, "producer starts");
    }
    int fallback = 0;
    for (int p = 0; p < PRODUCERS; ++p) {
        Test_Check(Sys_ThreadJoin(threads[p]) == 0, "producer fence ends done");
        fallback += producers[p].fallback;
    }
    Sys_JobsWait(jobs, &spawners);
    for (int i = 0; i < SLOTS; ++i)
        if (atomic_load(&hits[i]) != 1)
            Test_Check(false, "every job runs exactly once");
    Test_Check(atomic_load(&spawned) == SPAWNERS * 16, "every nested child ran");
    const Sys_JobsStats stats = Sys_JobsGetStats(jobs);
    Test_Check(stats.submitted + (uint64_t)fallback >= (uint64_t)SLOTS, "every job was taken or run by its producer");
    Test_Check(stats.completed == stats.submitted, "every taken job completed");
    Test_Check(Sys_JobsQueued(jobs) == 0, "the queue ends empty");
    check_counters_follow_fence(jobs);
    Sys_JobsDestroy(jobs);
    return EXIT_SUCCESS;
}
