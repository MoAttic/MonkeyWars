/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_JOBS_H
#define SYS_JOBS_H
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The bounded async worker pool: a fixed set of worker threads and a fixed size queue of jobs, for the work that must
 * never stall a frame (PNG decoding, pack reads, asset loading). A job is a function and a context. It runs once, on a
 * worker or on a thread that waits for it, and never on the guest arena: a job owns the memory it reads and writes
 * until its fence says it is done.
 *
 * Bounded: a full queue refuses a job (Sys_JobsSubmit answers false) and never grows, so a burst of loads applies back
 * pressure to its producer instead of memory. Sys_JobsSubmitOrRun runs a refused job on the caller.
 *
 * Completion fences: a Sys_JobFence counts the jobs submitted against it that have not finished. A zeroed fence is
 * done. Sys_JobsWait blocks until a fence is done, and runs queued jobs while it waits, so a wait from inside a job
 * (a worker waiting for the jobs it spawned) always makes progress and never deadlocks the pool.
 *
 * com_workerThreads picks the worker count: -1 (the default) sizes the pool from the processor count, 0 runs every job
 * on the thread that submits it (the pool without threads, for a debugger or a single core), and 1 to
 * SYS_JOBS_MAX_WORKERS asks for that many. */

#define SYS_CVAR_WORKER_THREADS "com_workerThreads"
#define SYS_WORKER_THREADS_DEFAULT "-1"

enum {
    SYS_JOBS_MAX_WORKERS = 16,
    SYS_JOBS_AUTO = -1,
    SYS_JOBS_DEFAULT_CAPACITY = 256
};

typedef void (*Sys_JobFn)(void *context);

typedef struct {
    _Atomic uint32_t pending;
} Sys_JobFence;

typedef struct Sys_Jobs Sys_Jobs;

typedef struct {
    uint64_t submitted; /* jobs the pool took, inline runs included */
    uint64_t completed; /* jobs that finished */
    uint64_t refused;   /* submits a full or stopping queue turned away */
    uint64_t assisted;  /* jobs a waiting thread ran instead of a worker */
} Sys_JobsStats;

/* The worker count a com_workerThreads value asks for. Text that is not a whole number in range answers SYS_JOBS_AUTO,
 * so a damaged config sizes the pool and never turns the threads off. */
int Sys_JobsParseWorkers(const char *value);
/* The worker count to start: requested workers clamped to SYS_JOBS_MAX_WORKERS, 0 for 0, and for SYS_JOBS_AUTO the
 * processors left after the simulation, render and audio threads, at least 1. */
unsigned Sys_JobsResolveWorkers(int requested, unsigned cpus);

/* Starts workers threads (0: every job runs on its submitter) behind a queue of capacity jobs (0: the default).
 * NULL when the OS gives no thread or memory. */
Sys_Jobs *Sys_JobsCreate(unsigned workers, size_t capacity);
/* Refuses new jobs, runs every queued one to the end, joins the workers and frees the pool. NULL is a no-op. */
void Sys_JobsDestroy(Sys_Jobs *jobs);
/* Queues run(context), counted on fence when fence is not NULL. False, with the fence unchanged, when the queue is full
 * or the pool is stopping. With no workers the job runs here before this returns. */
bool Sys_JobsSubmit(Sys_Jobs *jobs, Sys_JobFn run, void *context, Sys_JobFence *fence);
/* As Sys_JobsSubmit, and a refused job runs on the caller. Always answers with the job queued or done. */
void Sys_JobsSubmitOrRun(Sys_Jobs *jobs, Sys_JobFn run, void *context, Sys_JobFence *fence);
/* Runs one queued job on the caller. False when the queue was empty. */
bool Sys_JobsRunOne(Sys_Jobs *jobs);
/* Blocks until every job counted on fence finished, running queued jobs meanwhile. */
void Sys_JobsWait(Sys_Jobs *jobs, Sys_JobFence *fence);
bool Sys_JobFenceDone(const Sys_JobFence *fence);

unsigned Sys_JobsWorkers(const Sys_Jobs *jobs);
size_t Sys_JobsCapacity(const Sys_Jobs *jobs);
/* Jobs queued and not yet taken by a thread. */
size_t Sys_JobsQueued(Sys_Jobs *jobs);
Sys_JobsStats Sys_JobsGetStats(Sys_Jobs *jobs);
#endif
