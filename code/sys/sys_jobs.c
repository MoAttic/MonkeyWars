/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_jobs.h"
#include "sys/sys_thread.h"
#include "qcommon/com_format.h"
#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* One mutex guards the ring of queued jobs and the counters. Workers sleep on `work` while the ring is empty. Threads
 * in Sys_JobsWait sleep on `progress`, which every finished and every queued job broadcasts, so a waiter either sees its
 * fence done or finds a job to run. A finished job is counted before its fence drops, both under the mutex, so a thread
 * that saw the fence done reads counters that include the job. The decrement is the last touch of a fence, so its owner
 * may free it the moment it reads done. */

/* The threads the engine keeps for itself whatever the pool size: simulation, render and present, audio. */
enum { RESERVED_THREADS = 3 };

typedef struct {
    Sys_JobFn run;
    void *context;
    Sys_JobFence *fence;
} Job;

struct Sys_Jobs {
    Sys_Mutex *mutex;
    Sys_Cond *work, *progress;
    Job *ring;
    size_t capacity, head, count;
    bool stopping;
    Sys_JobsStats stats;
    unsigned worker_count;
    Sys_Thread *workers[SYS_JOBS_MAX_WORKERS];
};

/**
 * Reads a com_workerThreads value.
 *
 * @param value The cvar text, may be NULL.
 * @return The worker count it asks for, SYS_JOBS_AUTO for -1 or for text that is not a whole number of at least -1.
 */
int Sys_JobsParseWorkers(const char *value) {
    if (!value || !*value)
        return SYS_JOBS_AUTO;
    char *end = NULL;
    errno = 0;
    const long parsed = strtol(value, &end, 10);
    const bool unread = errno || end == value || *end;
    if (unread || parsed < SYS_JOBS_AUTO || parsed > INT_MAX)
        return SYS_JOBS_AUTO;
    return (int)parsed;
}

/**
 * Turns a requested worker count into the count to start.
 *
 * @param requested What com_workerThreads asks for.
 * @param cpus Logical processors.
 * @return 0 for 0, the request clamped to SYS_JOBS_MAX_WORKERS, or for SYS_JOBS_AUTO the processors past the
 *         engine's own threads, at least 1.
 */
unsigned Sys_JobsResolveWorkers(int requested, unsigned cpus) {
    unsigned workers;
    if (requested == 0)
        return 0;
    if (requested > 0)
        workers = (unsigned)requested;
    else
        workers = cpus > RESERVED_THREADS ? cpus - RESERVED_THREADS : 1u;
    return workers > SYS_JOBS_MAX_WORKERS ? SYS_JOBS_MAX_WORKERS : workers;
}

/**
 * Runs one job and marks it finished.
 *
 * @param jobs The pool.
 * @param job The job, copied out of the ring.
 * @param assisted True when a waiting thread runs it instead of a worker.
 */
static void run_job(Sys_Jobs *jobs, Job job, bool assisted) {
    job.run(job.context);
    Sys_MutexLock(jobs->mutex);
    jobs->stats.completed++;
    if (assisted)
        jobs->stats.assisted++;
    if (job.fence)
        atomic_fetch_sub_explicit(&job.fence->pending, 1u, memory_order_acq_rel);
    Sys_CondBroadcast(jobs->progress);
    Sys_MutexUnlock(jobs->mutex);
}

/**
 * Takes the oldest queued job. The caller holds the mutex.
 *
 * @param jobs The pool.
 * @param out Receives the job.
 * @return False when the ring is empty.
 */
static bool take_locked(Sys_Jobs *jobs, Job *out) {
    if (!jobs->count)
        return false;
    *out = jobs->ring[jobs->head];
    jobs->head = (jobs->head + 1) % jobs->capacity;
    jobs->count--;
    return true;
}

/**
 * The body of a worker: runs jobs until the pool stops and its ring is empty.
 *
 * @param context The pool.
 * @return 0.
 */
static int worker_main(void *context) {
    Sys_Jobs *jobs = context;
    for (;;) {
        Job job;
        Sys_MutexLock(jobs->mutex);
        while (!jobs->count && !jobs->stopping)
            Sys_CondWait(jobs->work, jobs->mutex);
        const bool took = take_locked(jobs, &job);
        Sys_MutexUnlock(jobs->mutex);
        if (!took)
            return 0;
        run_job(jobs, job, false);
    }
}

/**
 * Starts a pool.
 *
 * @param workers Worker threads to start, clamped to SYS_JOBS_MAX_WORKERS; 0 runs every job on its submitter.
 * @param capacity The most queued jobs, 0 for SYS_JOBS_DEFAULT_CAPACITY.
 * @return The pool, or NULL when the OS gave no thread or memory.
 */
Sys_Jobs *Sys_JobsCreate(unsigned workers, size_t capacity) {
    if (workers > SYS_JOBS_MAX_WORKERS)
        workers = SYS_JOBS_MAX_WORKERS;
    if (!capacity)
        capacity = SYS_JOBS_DEFAULT_CAPACITY;
    /* A ring whose byte size does not fit size_t never reaches the allocator. */
    if (capacity > SIZE_MAX / sizeof(Job))
        return NULL;
    Sys_Jobs *jobs = calloc(1, sizeof *jobs);
    if (!jobs)
        return NULL;
    jobs->capacity = capacity;
    jobs->ring = calloc(capacity, sizeof *jobs->ring);
    jobs->mutex = Sys_MutexCreate();
    jobs->work = Sys_CondCreate();
    jobs->progress = Sys_CondCreate();
    const bool synced = jobs->mutex && jobs->work && jobs->progress;
    if (!jobs->ring || !synced) {
        Sys_JobsDestroy(jobs);
        return NULL;
    }
    for (unsigned i = 0; i < workers; ++i) {
        char name[16];
        Com_Text(name, sizeof name, "jobs-%u", i);
        jobs->workers[i] = Sys_ThreadStart(name, worker_main, jobs);
        if (!jobs->workers[i]) {
            Sys_JobsDestroy(jobs);
            return NULL;
        }
        jobs->worker_count = i + 1;
    }
    return jobs;
}

/**
 * Stops a pool: refuses new jobs, finishes the queued ones, joins the workers and frees it.
 *
 * @param jobs The pool, may be NULL.
 */
void Sys_JobsDestroy(Sys_Jobs *jobs) {
    if (!jobs)
        return;
    if (jobs->mutex) {
        Sys_MutexLock(jobs->mutex);
        jobs->stopping = true;
        if (jobs->work)
            Sys_CondBroadcast(jobs->work);
        Sys_MutexUnlock(jobs->mutex);
    }
    for (unsigned i = 0; i < jobs->worker_count; ++i)
        (void)Sys_ThreadJoin(jobs->workers[i]);
    /* A pool with no workers still owns what was queued before the stop. */
    while (jobs->mutex && Sys_JobsRunOne(jobs)) {
    }
    Sys_CondDestroy(jobs->progress);
    Sys_CondDestroy(jobs->work);
    Sys_MutexDestroy(jobs->mutex);
    free(jobs->ring);
    free(jobs);
}

/**
 * Queues a job.
 *
 * @param jobs The pool.
 * @param run The job's function.
 * @param context Passed to run.
 * @param fence Counts the job until it finishes, may be NULL.
 * @return False, with the fence unchanged, when run is NULL, the queue is full or the pool is stopping.
 */
bool Sys_JobsSubmit(Sys_Jobs *jobs, Sys_JobFn run, void *context, Sys_JobFence *fence) {
    if (!jobs || !run)
        return false;
    const Job job = {run, context, fence};
    Sys_MutexLock(jobs->mutex);
    const bool full = jobs->worker_count && jobs->count == jobs->capacity;
    if (jobs->stopping || full) {
        jobs->stats.refused++;
        Sys_MutexUnlock(jobs->mutex);
        return false;
    }
    jobs->stats.submitted++;
    if (fence)
        atomic_fetch_add_explicit(&fence->pending, 1u, memory_order_relaxed);
    if (!jobs->worker_count) {
        Sys_MutexUnlock(jobs->mutex);
        run_job(jobs, job, false);
        return true;
    }
    jobs->ring[(jobs->head + jobs->count) % jobs->capacity] = job;
    jobs->count++;
    Sys_CondSignal(jobs->work);
    Sys_CondBroadcast(jobs->progress);
    Sys_MutexUnlock(jobs->mutex);
    return true;
}

/**
 * Queues a job, or runs it here when the pool refuses it.
 *
 * @param jobs The pool.
 * @param run The job's function.
 * @param context Passed to run.
 * @param fence Counts the job while it is queued, may be NULL.
 */
void Sys_JobsSubmitOrRun(Sys_Jobs *jobs, Sys_JobFn run, void *context, Sys_JobFence *fence) {
    if (!run || Sys_JobsSubmit(jobs, run, context, fence))
        return;
    run(context);
}

/**
 * Runs one queued job on the calling thread.
 *
 * @param jobs The pool.
 * @return False when nothing was queued.
 */
bool Sys_JobsRunOne(Sys_Jobs *jobs) {
    if (!jobs)
        return false;
    Job job;
    Sys_MutexLock(jobs->mutex);
    const bool took = take_locked(jobs, &job);
    Sys_MutexUnlock(jobs->mutex);
    if (took)
        run_job(jobs, job, true);
    return took;
}

/**
 * Tells whether every job counted on a fence finished.
 *
 * @param fence The fence.
 * @return True when none is pending.
 */
bool Sys_JobFenceDone(const Sys_JobFence *fence) {
    return atomic_load_explicit(&fence->pending, memory_order_acquire) == 0;
}

/**
 * Blocks until a fence is done, running queued jobs while it waits.
 *
 * @param jobs The pool the fence's jobs went to.
 * @param fence The fence.
 */
void Sys_JobsWait(Sys_Jobs *jobs, Sys_JobFence *fence) {
    while (!Sys_JobFenceDone(fence)) {
        if (Sys_JobsRunOne(jobs))
            continue;
        Sys_MutexLock(jobs->mutex);
        while (!Sys_JobFenceDone(fence) && !jobs->count)
            Sys_CondWait(jobs->progress, jobs->mutex);
        Sys_MutexUnlock(jobs->mutex);
    }
}

/**
 * Counts a pool's worker threads.
 *
 * @param jobs The pool.
 * @return Its workers, 0 when every job runs on its submitter.
 */
unsigned Sys_JobsWorkers(const Sys_Jobs *jobs) {
    return jobs ? jobs->worker_count : 0u;
}

/**
 * Gives a pool's queue size.
 *
 * @param jobs The pool.
 * @return The most jobs it queues at once.
 */
size_t Sys_JobsCapacity(const Sys_Jobs *jobs) {
    return jobs ? jobs->capacity : 0;
}

/**
 * Counts the jobs no thread took yet.
 *
 * @param jobs The pool.
 * @return The queued jobs.
 */
size_t Sys_JobsQueued(Sys_Jobs *jobs) {
    if (!jobs)
        return 0;
    Sys_MutexLock(jobs->mutex);
    const size_t count = jobs->count;
    Sys_MutexUnlock(jobs->mutex);
    return count;
}

/**
 * Reads a pool's counters.
 *
 * @param jobs The pool.
 * @return A copy of the counters.
 */
Sys_JobsStats Sys_JobsGetStats(Sys_Jobs *jobs) {
    if (!jobs)
        return (Sys_JobsStats){0};
    Sys_MutexLock(jobs->mutex);
    const Sys_JobsStats stats = jobs->stats;
    Sys_MutexUnlock(jobs->mutex);
    return stats;
}
