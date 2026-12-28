/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A worker pool for unit tests that never runs on its own. A job starts and stays unfinished, as on a slow machine,
 * until the test runs it or the code under test waits for it. So a test counts the frames that went on meanwhile.
 */
#ifndef TESTS_FAKE_JOBS_H
#define TESTS_FAKE_JOBS_H

#include <stdatomic.h>
#include <stddef.h>

#include "sys/sys_jobs.h"
#include "test_check.h"

/** The job that waits to run, and what the code under test did with the pool. */
static struct {
    Sys_JobFn run;
    void *context;
    Sys_JobFence *fence;
    int started; /* jobs taken since the test last cleared it */
    int waited;  /* waits for a job that had not run */
} s_jobs;

/** Runs the waiting job, as a worker that got to it. Without one it does nothing. */
static void FakeJobs_Run(void) {
    if (s_jobs.run == nullptr)
        return;
    const Sys_JobFn run = s_jobs.run;
    s_jobs.run = nullptr;
    run(s_jobs.context);
    atomic_store(&s_jobs.fence->pending, 0u);
}

Sys_Jobs *Com_ThreadsJobs(void) { return (Sys_Jobs *)&s_jobs; }

void Sys_JobsSubmitOrRun(Sys_Jobs *jobs, Sys_JobFn run, void *context, Sys_JobFence *fence) {
    Test_Check(jobs == Com_ThreadsJobs() && s_jobs.run == nullptr, "one job at a time goes to the pool");
    atomic_store(&fence->pending, 1u);
    s_jobs.run = run;
    s_jobs.context = context;
    s_jobs.fence = fence;
    ++s_jobs.started;
}

void Sys_JobsWait(Sys_Jobs *jobs, Sys_JobFence *fence) {
    Test_Check(jobs == Com_ThreadsJobs() && fence == s_jobs.fence, "the wait is for the job that runs");
    s_jobs.waited += s_jobs.run != nullptr;
    FakeJobs_Run();
}

bool Sys_JobFenceDone(const Sys_JobFence *fence) { return atomic_load(&fence->pending) == 0; }

#endif
