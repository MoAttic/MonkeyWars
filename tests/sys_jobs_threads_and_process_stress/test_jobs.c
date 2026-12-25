/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The job pool at its edges: zero, one, maximum and impossible sizes, NULL arguments, a full queue,
 * a pool destroyed with work queued or while a job still submits, and short lived pools under
 * several producers. */
#include <limits.h>
#include <stdatomic.h>
#include <stdint.h>

#include "sys/sys_jobs.h"
#include "sys/sys_thread.h"
#include "test_check.h"

static atomic_uint ran;

static void count_job(void *context) {
    (void)context;
    atomic_fetch_add(&ran, 1u);
}

typedef struct {
    Sys_Fence started, release;
    uint64_t thread;
} Gate;

static void gate_job(void *context) {
    Gate *gate = context;
    Sys_FenceSignal(&gate->started, 1);
    Sys_FenceWait(&gate->release, 1);
}

static void note_thread(void *context) {
    *(uint64_t *)context = Sys_ThreadCurrent();
}

static void test_worker_counts(void) {
    const char *const damaged[] = {NULL,  "",    "-2",   "1.5", "4 ",
                                   "nan", "inf", "0x10", "--1", "99999999999999999999999"};
    for (size_t i = 0; i < sizeof damaged / sizeof *damaged; ++i)
        Test_Check(Sys_JobsParseWorkers(damaged[i]) == SYS_JOBS_AUTO,
                   "damaged text sizes the pool");
    Test_Check(Sys_JobsParseWorkers("0") == 0 && Sys_JobsParseWorkers("2147483647") == INT_MAX,
               "whole numbers are read");
    Test_Check(Sys_JobsParseWorkers("2147483648") == SYS_JOBS_AUTO, "a number past int is refused");
    Test_Check(Sys_JobsResolveWorkers(0, UINT_MAX) == 0, "zero stays zero");
    Test_Check(Sys_JobsResolveWorkers(INT_MAX, 0) == SYS_JOBS_MAX_WORKERS, "a huge request clamps");
    Test_Check(Sys_JobsResolveWorkers(SYS_JOBS_AUTO, 0) == 1 &&
                   Sys_JobsResolveWorkers(INT_MIN, 3) == 1,
               "auto keeps one worker on a small host");
    Test_Check(Sys_JobsResolveWorkers(SYS_JOBS_AUTO, UINT_MAX) == SYS_JOBS_MAX_WORKERS,
               "auto clamps on a huge host");
}

static void test_null_and_empty(void) {
    Sys_JobFence fence = {0};
    uint64_t thread = 0;
    Test_Check(!Sys_JobsSubmit(NULL, count_job, NULL, &fence) && !Sys_JobsRunOne(NULL),
               "no pool takes no job");
    Sys_JobsSubmitOrRun(NULL, note_thread, &thread, &fence);
    Test_Check(thread == Sys_ThreadCurrent(), "with no pool the job runs on the caller");
    Sys_JobsSubmitOrRun(NULL, NULL, NULL, NULL);
    Sys_JobsWait(NULL, &fence);
    Sys_JobsDestroy(NULL);
    const Sys_JobsStats none = Sys_JobsGetStats(NULL);
    Test_Check(!Sys_JobsWorkers(NULL) && !Sys_JobsCapacity(NULL) && !Sys_JobsQueued(NULL) &&
                   !none.submitted && !none.completed && !none.refused && !none.assisted,
               "queries of no pool answer zero");

    Sys_Jobs *jobs = Sys_JobsCreate(0, 0);
    Test_Check(jobs && Sys_JobsCapacity(jobs) == SYS_JOBS_DEFAULT_CAPACITY, "zero capacity");
    Test_Check(!Sys_JobsSubmit(jobs, NULL, NULL, &fence) && Sys_JobFenceDone(&fence),
               "an empty callback is refused and counts nothing");
    Sys_JobsSubmitOrRun(jobs, NULL, NULL, &fence);
    Sys_JobsWait(jobs, &fence);
    Test_Check(!Sys_JobsRunOne(jobs) && Sys_JobsGetStats(jobs).submitted == 0, "nothing was taken");
    Sys_JobsDestroy(jobs);

    Test_Check(!Sys_JobsCreate(0, SIZE_MAX) && !Sys_JobsCreate(2, SIZE_MAX / 2),
               "a ring past size_t is refused");
    jobs = Sys_JobsCreate(UINT_MAX, 1);
    Test_Check(jobs && Sys_JobsWorkers(jobs) == SYS_JOBS_MAX_WORKERS, "workers clamp to the max");
    Sys_JobsDestroy(jobs);
}

static void test_full_queue(void) {
    Gate gate = {0};
    Test_Check(Sys_FenceInit(&gate.started, 0) && Sys_FenceInit(&gate.release, 0), "gate");
    Sys_Jobs *jobs = Sys_JobsCreate(1, 2);
    Test_Check(jobs && Sys_JobsSubmit(jobs, gate_job, &gate, NULL), "the worker takes the gate");
    Sys_FenceWait(&gate.started, 1);
    atomic_store(&ran, 0);
    Sys_JobFence fence = {0};
    Test_Check(Sys_JobsSubmit(jobs, count_job, NULL, &fence) &&
                   Sys_JobsSubmit(jobs, count_job, NULL, &fence),
               "the queue fills");
    Test_Check(!Sys_JobsSubmit(jobs, count_job, NULL, &fence) && atomic_load(&fence.pending) == 2,
               "a full queue refuses and leaves the fence");
    Test_Check(Sys_JobsQueued(jobs) == 2 && Sys_JobsGetStats(jobs).refused == 1, "counted");
    Sys_JobsSubmitOrRun(jobs, note_thread, &gate.thread, &fence);
    Test_Check(gate.thread == Sys_ThreadCurrent(), "a refused job runs on the caller");
    Sys_JobsWait(jobs, &fence);
    Test_Check(atomic_load(&ran) == 2 && Sys_JobsGetStats(jobs).assisted == 2,
               "the waiter ran the queued jobs while the worker was held");
    Sys_FenceSignal(&gate.release, 1);
    Sys_JobsDestroy(jobs);
    Sys_FenceClose(&gate.started);
    Sys_FenceClose(&gate.release);
}

static void test_destroy_drains(void) {
    for (unsigned workers = 0; workers <= 4; ++workers) {
        atomic_store(&ran, 0);
        Sys_Jobs *jobs = Sys_JobsCreate(workers, 32);
        Test_Check(jobs != NULL, "pool");
        unsigned accepted = 0;
        for (int i = 0; i < 64; ++i)
            accepted += Sys_JobsSubmit(jobs, count_job, NULL, NULL) ? 1u : 0u;
        Sys_JobsDestroy(jobs);
        Test_Check(accepted && atomic_load(&ran) == accepted, "every accepted job ran once");
    }
}

typedef struct {
    Sys_Jobs *jobs;
    Sys_Fence started;
    atomic_bool refused;
} Stopper;

/* The only worker is in this job and the job drains what it queues, so only a stopping pool refuses
 * it. */
static void submit_until_stopped(void *context) {
    Stopper *stopper = context;
    Sys_FenceSignal(&stopper->started, 1);
    while (Sys_JobsSubmit(stopper->jobs, count_job, NULL, NULL))
        (void)Sys_JobsRunOne(stopper->jobs);
    atomic_store(&stopper->refused, true);
}

static void test_submit_during_destroy(void) {
    Stopper stopper = {.jobs = Sys_JobsCreate(1, 4)};
    Test_Check(stopper.jobs && Sys_FenceInit(&stopper.started, 0), "stopper");
    Test_Check(Sys_JobsSubmit(stopper.jobs, submit_until_stopped, &stopper, NULL), "queued");
    Sys_FenceWait(&stopper.started, 1);
    Sys_JobsDestroy(stopper.jobs);
    Test_Check(atomic_load(&stopper.refused), "a stopping pool refuses new jobs");
    Sys_FenceClose(&stopper.started);
}

enum { PRODUCERS = 4, PER_PRODUCER = 100 };

static int produce(void *context) {
    Sys_Jobs *jobs = context;
    Sys_JobFence fence = {0};
    for (int i = 0; i < PER_PRODUCER; ++i)
        Sys_JobsSubmitOrRun(jobs, count_job, NULL, &fence);
    Sys_JobsWait(jobs, &fence);
    return Sys_JobFenceDone(&fence) ? 1 : 0;
}

static void test_churn(void) {
    atomic_store(&ran, 0);
    for (unsigned cycle = 0; cycle < 24; ++cycle) {
        Sys_Jobs *jobs = Sys_JobsCreate(cycle % 3, 1);
        Sys_JobFence fence = {0};
        Test_Check(jobs != NULL, "pool");
        Sys_JobsSubmitOrRun(jobs, count_job, NULL, &fence);
        Sys_JobsWait(jobs, &fence);
        Sys_JobsDestroy(jobs);
    }
    Test_Check(atomic_load(&ran) == 24, "every short lived pool ran its job");

    atomic_store(&ran, 0);
    Sys_Jobs *jobs = Sys_JobsCreate(3, 1);
    Test_Check(jobs != NULL, "pool");
    Sys_Thread *producers[PRODUCERS];
    for (int i = 0; i < PRODUCERS; ++i) {
        producers[i] = Sys_ThreadStart("producer", produce, jobs);
        Test_Check(producers[i] != NULL, "producer starts");
    }
    for (int i = 0; i < PRODUCERS; ++i)
        Test_Check(Sys_ThreadJoin(producers[i]) == 1, "each producer's fence finished");
    const unsigned total = (unsigned)PRODUCERS * PER_PRODUCER;
    Test_Check(atomic_load(&ran) == total, "no job was lost or doubled");
    const Sys_JobsStats stats = Sys_JobsGetStats(jobs);
    Test_Check(stats.submitted == stats.completed && stats.submitted + stats.refused == total,
               "the counters balance");
    Sys_JobsDestroy(jobs);
}

int main(void) {
    test_worker_counts();
    test_null_and_empty();
    test_full_queue();
    test_destroy_drains();
    test_submit_during_destroy();
    test_churn();
    return 0;
}
