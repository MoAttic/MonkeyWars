/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The worker pool switched live: the size changes with the cvar, queued jobs finish before the old pool goes, the render
 * thread setting is kept with r_smp 0 and 1, and a pool that was never started or a missing request is refused. */
#include "qcommon/com_threads.h"
#include "sys/sys_jobs.h"
#include "test_check.h"

#include <limits.h>
#include <stdatomic.h>

static _Atomic int ran;

static void count_job(void *context) {
    (void)context;
    atomic_fetch_add(&ran, 1);
}

int main(void) {
    const Com_ThreadingSettings two = {.worker_threads = 2, .smp = false};
    Test_Check(!Com_ThreadsReconfigure(&two), "a pool that never started cannot be reconfigured");
    Test_Check(!Com_ThreadsStart(nullptr), "a start without settings is refused");
    Test_Check(Com_ThreadsStart(&two), "the pool starts with two workers");
    Test_Check(!Com_ThreadsStart(&two), "a second start is refused");
    Sys_Jobs *first = Com_ThreadsJobs();
    Test_Check(first && Sys_JobsWorkers(first) == 2, "two workers run");
    Test_Check(!Com_ThreadsReconfigure(nullptr), "a missing request is refused");

    /* Jobs in flight finish before the old pool is gone. */
    Sys_JobFence fence = {0};
    for (int i = 0; i < 40; ++i)
        Sys_JobsSubmitOrRun(first, count_job, nullptr, &fence);
    const Com_ThreadingSettings inline_pool = {.worker_threads = 0, .smp = true};
    Test_Check(Com_ThreadsReconfigure(&inline_pool), "the pool switches to inline jobs with the render thread on");
    Test_Check(atomic_load(&ran) == 40, "every job of the old pool finished");
    Sys_Jobs *second = Com_ThreadsJobs();
    Test_Check(second && Sys_JobsWorkers(second) == 0, "no workers run the jobs now");
    Test_Check(Com_ThreadsSettings().worker_threads == 0 && Com_ThreadsSettings().smp, "the applied settings follow");
    Sys_JobsSubmitOrRun(second, count_job, nullptr, nullptr);
    Test_Check(atomic_load(&ran) == 41, "an inline pool runs the job on the caller");

    /* The same size keeps the pool and only moves the render thread setting, with r_smp 0 and 1. */
    const Com_ThreadingSettings same_off = {.worker_threads = 0, .smp = false};
    Test_Check(Com_ThreadsReconfigure(&same_off) && Com_ThreadsJobs() == second && !Com_ThreadsSettings().smp,
               "r_smp 0 keeps the pool");
    const Com_ThreadingSettings same_on = {.worker_threads = 0, .smp = true};
    Test_Check(Com_ThreadsReconfigure(&same_on) && Com_ThreadsJobs() == second && Com_ThreadsSettings().smp,
               "r_smp 1 keeps the pool");

    const Com_ThreadingSettings four = {.worker_threads = 4, .smp = false};
    Test_Check(Com_ThreadsReconfigure(&four), "the pool grows to four workers");
    Sys_Jobs *third = Com_ThreadsJobs();
    Test_Check(third && Sys_JobsWorkers(third) == 4, "four workers run");
    Sys_JobFence wide = {0};
    for (int i = 0; i < 100; ++i)
        Sys_JobsSubmitOrRun(third, count_job, nullptr, &wide);
    Sys_JobsWait(third, &wide);
    Test_Check(atomic_load(&ran) == 141, "the new pool runs its jobs");

    const Com_ThreadingSettings huge = {.worker_threads = INT_MAX, .smp = false};
    Test_Check(Com_ThreadsReconfigure(&huge) && Sys_JobsWorkers(Com_ThreadsJobs()) == SYS_JOBS_MAX_WORKERS,
               "a huge request is capped");
    const Com_ThreadingSettings automatic = {.worker_threads = INT_MIN, .smp = false};
    Test_Check(Com_ThreadsReconfigure(&automatic), "a negative request sizes the pool itself");
    const unsigned chosen = Sys_JobsWorkers(Com_ThreadsJobs());
    Test_Check(chosen >= 1 && chosen <= SYS_JOBS_MAX_WORKERS, "the chosen size is inside the pool limits");

    Com_ThreadsShutdown();
    Test_Check(Com_ThreadsJobs() == nullptr, "shut down");
    Test_Check(!Com_ThreadsReconfigure(&two), "a shut down pool cannot be reconfigured");
    Test_Check(Com_ThreadsSettings().worker_threads == 0 && !Com_ThreadsSettings().smp, "the settings are forgotten");
    return 0;
}
