/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_jobs.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include <stdatomic.h>

/* The pool's contract: com_workerThreads parsing and sizing, the inline pool, completion fences, the bounded queue's
 * refusal and the caller run fallback, assisted waits and the drain on destroy. */

static void add_one(void *context) {
    atomic_fetch_add((_Atomic int *)context, 1);
}

typedef struct {
    Sys_Fence *gate;
    _Atomic int *ran;
} Gated;

/* Holds its worker until the test opens the gate, so the queue behind it fills deterministically. */
static void wait_gate(void *context) {
    Gated *gated = context;
    Sys_FenceWait(gated->gate, 1);
    atomic_fetch_add(gated->ran, 1);
}

typedef struct {
    Sys_Jobs *jobs;
    _Atomic int *ran;
} Spawner;

/* A job that submits children and waits on them from inside the pool. */
static void spawn_children(void *context) {
    Spawner *spawner = context;
    Sys_JobFence children = {0};
    for (int i = 0; i < 8; ++i)
        Sys_JobsSubmitOrRun(spawner->jobs, add_one, spawner->ran, &children);
    Sys_JobsWait(spawner->jobs, &children);
    atomic_fetch_add(spawner->ran, 100);
}

int main(void) {
    Test_Check(Sys_JobsParseWorkers(NULL) == SYS_JOBS_AUTO && Sys_JobsParseWorkers("") == SYS_JOBS_AUTO,
               "an empty value sizes the pool");
    Test_Check(Sys_JobsParseWorkers("-1") == SYS_JOBS_AUTO && Sys_JobsParseWorkers("0") == 0 &&
                   Sys_JobsParseWorkers("6") == 6,
               "whole numbers parse");
    Test_Check(Sys_JobsParseWorkers("-2") == SYS_JOBS_AUTO && Sys_JobsParseWorkers("4x") == SYS_JOBS_AUTO &&
                   Sys_JobsParseWorkers("auto") == SYS_JOBS_AUTO && Sys_JobsParseWorkers("99999999999") == SYS_JOBS_AUTO,
               "damaged text sizes the pool and never turns threads off");
    Test_Check(Sys_JobsResolveWorkers(0, 32) == 0, "0 is the inline pool");
    Test_Check(Sys_JobsResolveWorkers(3, 1) == 3, "an explicit count is honoured");
    Test_Check(Sys_JobsResolveWorkers(100, 64) == SYS_JOBS_MAX_WORKERS, "an explicit count is clamped");
    Test_Check(Sys_JobsResolveWorkers(SYS_JOBS_AUTO, 1) == 1 && Sys_JobsResolveWorkers(SYS_JOBS_AUTO, 3) == 1,
               "auto keeps one worker on a small machine");
    Test_Check(Sys_JobsResolveWorkers(SYS_JOBS_AUTO, 8) == 5, "auto leaves the engine's three threads");
    Test_Check(Sys_JobsResolveWorkers(SYS_JOBS_AUTO, 128) == SYS_JOBS_MAX_WORKERS, "auto is clamped");

    Sys_JobsStats none = Sys_JobsGetStats(NULL);
    Test_Check(!Sys_JobsRunOne(NULL) && Sys_JobsWorkers(NULL) == 0 && Sys_JobsCapacity(NULL) == 0 &&
                   Sys_JobsQueued(NULL) == 0 && none.submitted == 0 && none.completed == 0,
               "no pool holds and runs nothing");
    Test_Check(!Sys_JobsCreate(1, SIZE_MAX), "a queue past memory is refused");

    _Atomic int ran = 0;
    Sys_JobFence fence = {0};
    Test_Check(Sys_JobFenceDone(&fence), "a zeroed fence is done");

    Sys_Jobs *inline_pool = Sys_JobsCreate(0, 4);
    Test_Check(inline_pool && Sys_JobsWorkers(inline_pool) == 0 && Sys_JobsCapacity(inline_pool) == 4,
               "inline pool starts");
    for (int i = 0; i < 10; ++i)
        Test_Check(Sys_JobsSubmit(inline_pool, add_one, &ran, &fence), "inline pool takes any number of jobs");
    Test_Check(atomic_load(&ran) == 10 && Sys_JobFenceDone(&fence), "inline jobs finish before submit returns");
    Test_Check(!Sys_JobsSubmit(inline_pool, NULL, NULL, &fence), "a job needs a function");
    Sys_JobsStats stats = Sys_JobsGetStats(inline_pool);
    Test_Check(stats.submitted == 10 && stats.completed == 10 && stats.refused == 0, "inline counters");
    Sys_JobsDestroy(inline_pool);
    Sys_JobsDestroy(NULL);

    Sys_Jobs *jobs = Sys_JobsCreate(1, 2);
    Test_Check(jobs && Sys_JobsWorkers(jobs) == 1, "one worker pool starts");
    Sys_Fence gate;
    Test_Check(Sys_FenceInit(&gate, 0), "gate");
    _Atomic int gated_ran = 0;
    Gated gated = {&gate, &gated_ran};
    Sys_JobFence held = {0};
    Test_Check(Sys_JobsSubmit(jobs, wait_gate, &gated, &held), "the gated job is queued");
    while (Sys_JobsQueued(jobs) != 0) {
    }
    /* The worker holds the gated job, so the ring of two fills and then refuses. */
    Test_Check(Sys_JobsSubmit(jobs, add_one, &ran, &fence) && Sys_JobsSubmit(jobs, add_one, &ran, &fence),
               "the queue takes up to its capacity");
    Test_Check(!Sys_JobsSubmit(jobs, add_one, &ran, &fence), "a full queue refuses");
    Test_Check(atomic_load(&fence.pending) == 2, "a refused job leaves its fence unchanged");
    Sys_JobsSubmitOrRun(jobs, add_one, &ran, NULL);
    Test_Check(atomic_load(&ran) == 11, "a refused job runs on the caller");
    Test_Check(!Sys_JobFenceDone(&held) && !Sys_JobFenceDone(&fence), "fences stay pending behind the gate");
    Sys_FenceSignal(&gate, 1);
    Sys_JobsWait(jobs, &fence);
    Sys_JobsWait(jobs, &held);
    Test_Check(atomic_load(&ran) == 13 && atomic_load(&gated_ran) == 1, "every queued job ran");
    stats = Sys_JobsGetStats(jobs);
    Test_Check(stats.submitted == 3 && stats.refused == 2 && stats.completed == 3, "bounded queue counters");

    Spawner spawner = {jobs, &ran};
    Sys_JobFence parent = {0};
    Test_Check(Sys_JobsSubmit(jobs, spawn_children, &spawner, &parent), "parent job queued");
    Sys_JobsWait(jobs, &parent);
    Test_Check(atomic_load(&ran) == 13 + 8 + 100, "a job waits on its children inside a one worker pool");

    for (int i = 0; i < 2; ++i)
        Sys_JobsSubmitOrRun(jobs, add_one, &ran, NULL);
    Sys_JobsDestroy(jobs);
    Test_Check(atomic_load(&ran) == 13 + 8 + 100 + 2, "destroy drains the queue");
    Sys_FenceClose(&gate);
    return 0;
}
