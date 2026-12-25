/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Determinism of the worker pool (sys/sys_jobs.h) and the lifecycle of the thread primitives
 * (sys/sys_thread.h). One argument picks the group: jobs, lifecycle or matrix. Every thread is
 * joined before the fence, condition or mutex it touched is closed: a signaller is still inside
 * Sys_FenceSignal after a waiter saw its value. */
#include "det_support.h"
#include "sys/sys_jobs.h"
#include "sys/sys_process.h"
#include "sys/sys_public.h"
#include "sys/sys_thread.h"

#include <SDL3/SDL_stdinc.h>
#include <stdatomic.h>
#include <stdio.h>

enum { ITEMS = 4096, CHUNK = 64, CHUNKS = ITEMS / CHUNK, PARENTS = 16 };

static const unsigned worker_counts[] = {0, 1, 2, 4, 8};
enum { WORKER_COUNTS = sizeof worker_counts / sizeof worker_counts[0] };

typedef struct {
    uint64_t *out;
    float *real;
    uint32_t first;
    _Atomic uint64_t *sum;
    _Atomic uint64_t *mix;
} Chunk;

/* Independent work: each item depends on its index alone. The atomic reductions are order
 * independent. */
static void work_chunk(void *context) {
    const Chunk *chunk = context;
    for (uint32_t i = chunk->first; i < chunk->first + CHUNK; ++i) {
        uint64_t value = (uint64_t)i + UINT64_C(0x9E3779B97F4A7C15);
        float real = (float)i * 0.001f;
        for (int round = 0; round < 16; ++round) {
            value = (value ^ (value >> 30U)) * UINT64_C(0xBF58476D1CE4E5B9);
            real = real * 1.0009765625f + 0.125f;
        }
        chunk->out[i] = value;
        chunk->real[i] = real;
        atomic_fetch_add_explicit(chunk->sum, value, memory_order_relaxed);
        atomic_fetch_xor_explicit(chunk->mix, value * 31u, memory_order_relaxed);
    }
}

typedef struct {
    Sys_Jobs *jobs;
    Chunk *chunks;
} Parent;

/* A job that spawns its share of the chunks and waits for them from inside the pool. */
static void work_parent(void *context) {
    const Parent *parent = context;
    Sys_JobFence children = {0};
    for (int i = 0; i < CHUNKS / PARENTS; ++i)
        Sys_JobsSubmitOrRun(parent->jobs, work_chunk, &parent->chunks[i], &children);
    Sys_JobsWait(parent->jobs, &children);
}

/* Runs the whole batch on a fresh pool over poisoned storage and reduces it to one digest. */
static uint64_t run_batch(unsigned workers, size_t capacity, int fill, bool nested) {
    det_scribble_heap(fill);
    uint64_t *out = det_poisoned(ITEMS * sizeof *out, fill);
    float *real = det_poisoned(ITEMS * sizeof *real, fill);
    Chunk *chunks = det_poisoned(CHUNKS * sizeof *chunks, fill);
    Parent *parents = det_poisoned(PARENTS * sizeof *parents, fill);
    _Atomic uint64_t sum = 0, mix = 0;

    Sys_Jobs *jobs = Sys_JobsCreate(workers, capacity);
    Test_Check(jobs && Sys_JobsWorkers(jobs) == workers, "the pool starts with the asked workers");
    for (uint32_t i = 0; i < CHUNKS; ++i)
        chunks[i] = (Chunk){out, real, i * CHUNK, &sum, &mix};

    Sys_JobFence fence = {0};
    uint64_t expected_jobs = CHUNKS;
    if (nested) {
        for (int i = 0; i < PARENTS; ++i) {
            parents[i] = (Parent){jobs, &chunks[(size_t)i * (CHUNKS / PARENTS)]};
            Sys_JobsSubmitOrRun(jobs, work_parent, &parents[i], &fence);
        }
        expected_jobs += PARENTS;
    } else {
        for (int i = 0; i < CHUNKS; ++i)
            Sys_JobsSubmitOrRun(jobs, work_chunk, &chunks[i], &fence);
    }
    Sys_JobsWait(jobs, &fence);
    Test_Check(Sys_JobFenceDone(&fence) && Sys_JobsQueued(jobs) == 0, "the batch drains");
    const Sys_JobsStats stats = Sys_JobsGetStats(jobs);
    Test_Check(stats.completed == stats.submitted, "every job the pool took finished");
    /* A refused job ran on its caller and is not counted as submitted. */
    Test_Check(stats.submitted + stats.refused == expected_jobs,
               "every job was taken or refused once");
    Sys_JobsDestroy(jobs);

    uint64_t digest = det_digest(DET_DIGEST_SEED, out, ITEMS * sizeof *out);
    digest = det_digest(digest, real, ITEMS * sizeof *real);
    digest = det_digest_u64(digest, atomic_load(&sum));
    digest = det_digest_u64(digest, atomic_load(&mix));
    free(parents);
    free(chunks);
    free(real);
    free(out);
    return digest;
}

static void serial_and_parallel_agree(void) {
    const uint64_t serial = run_batch(0, 0, DET_POISON_A, false);
    for (size_t i = 0; i < WORKER_COUNTS; ++i) {
        const unsigned workers = worker_counts[i];
        Test_Check(run_batch(workers, 0, DET_POISON_A, false) == serial,
                   "a parallel batch matches the serial one");
        Test_Check(run_batch(workers, 3, DET_POISON_A, false) == serial,
                   "a batch under back pressure matches");
        Test_Check(run_batch(workers, 4, DET_POISON_A, true) == serial,
                   "nested waits match and never deadlock");
    }
}

static void count_one(void *context) {
    atomic_fetch_add((_Atomic int *)context, 1);
}

static void empty_batches(void) {
    for (size_t i = 0; i < WORKER_COUNTS; ++i) {
        Sys_Jobs *jobs = Sys_JobsCreate(worker_counts[i], 0);
        Test_Check(jobs && Sys_JobsCapacity(jobs) == SYS_JOBS_DEFAULT_CAPACITY,
                   "the default capacity");
        Sys_JobFence fence = {0};
        for (int round = 0; round < 32; ++round)
            Sys_JobsWait(jobs, &fence);
        Test_Check(!Sys_JobsRunOne(jobs) && Sys_JobsQueued(jobs) == 0,
                   "an empty pool has nothing to run");
        const Sys_JobsStats stats = Sys_JobsGetStats(jobs);
        Test_Check(!stats.submitted && !stats.completed && !stats.refused && !stats.assisted,
                   "no job was counted");
        Sys_JobsDestroy(jobs);
    }
}

typedef struct {
    Sys_Fence entered;
    Sys_Fence open;
    _Atomic uint64_t arrived;
    _Atomic int ran;
} Gate;

/* Holds its worker until the gate opens, after saying it arrived. */
static void hold_worker(void *context) {
    Gate *gate = context;
    Sys_FenceSignal(&gate->entered, atomic_fetch_add(&gate->arrived, 1u) + 1u);
    Sys_FenceWait(&gate->open, 1);
    atomic_fetch_add(&gate->ran, 1);
}

static void full_queue_pushes_back(unsigned workers) {
    enum { CAPACITY = 5, REFUSALS = 7 };
    Gate gate = {0};
    Test_Check(Sys_FenceInit(&gate.entered, 0) && Sys_FenceInit(&gate.open, 0),
               "gate fences start");
    Sys_Jobs *jobs = Sys_JobsCreate(workers, CAPACITY);
    Test_Check(jobs != NULL, "the gated pool starts");
    Sys_JobFence held = {0}, queued = {0};
    /* One at a time: there may be more workers than the ring has slots. */
    for (unsigned i = 0; i < workers; ++i) {
        Test_Check(Sys_JobsSubmit(jobs, hold_worker, &gate, &held), "a gate job is queued");
        Test_Check(Sys_FenceWaitFor(&gate.entered, i + 1u, 5000), "a worker takes it and is held");
    }

    _Atomic int ran = 0;
    for (int i = 0; i < CAPACITY; ++i)
        Test_Check(Sys_JobsSubmit(jobs, count_one, &ran, &queued), "the ring takes its capacity");
    for (int i = 0; i < REFUSALS; ++i)
        Test_Check(!Sys_JobsSubmit(jobs, count_one, &ran, &queued), "a full ring refuses");
    Test_Check(Sys_JobsQueued(jobs) == CAPACITY && atomic_load(&queued.pending) == CAPACITY,
               "a refusal changes neither the ring nor the fence");
    Sys_JobsSubmitOrRun(jobs, count_one, &ran, &queued);
    Test_Check(atomic_load(&ran) == 1, "a refused job runs on its caller");
    const Sys_JobsStats full = Sys_JobsGetStats(jobs);
    Test_Check(full.submitted == workers + CAPACITY && full.refused == REFUSALS + 1 &&
                   full.completed == 0,
               "back pressure counters");

    Sys_FenceSignal(&gate.open, 1);
    Sys_JobsWait(jobs, &held);
    Sys_JobsWait(jobs, &queued);
    Test_Check(atomic_load(&ran) == CAPACITY + 1 && atomic_load(&gate.ran) == (int)workers,
               "nothing is lost");
    Sys_JobsDestroy(jobs);
    Sys_FenceClose(&gate.open);
    Sys_FenceClose(&gate.entered);
}

/* Init and shutdown with work still queued: destroy drains it, and SDL holds no more blocks than
 * after a warm up. */
static void cycles_leak_nothing(void) {
    enum { CYCLES = 8, JOBS = 40 };
    int baseline = 0;
    for (int cycle = 0; cycle <= CYCLES; ++cycle) {
        for (size_t i = 0; i < WORKER_COUNTS; ++i) {
            Sys_Jobs *jobs = Sys_JobsCreate(worker_counts[i], JOBS);
            Test_Check(jobs != NULL, "a cycle starts");
            _Atomic int ran = 0;
            for (int job = 0; job < JOBS; ++job)
                Test_Check(Sys_JobsSubmit(jobs, count_one, &ran, NULL), "a cycle queues its jobs");
            Sys_JobsDestroy(jobs);
            Test_Check(atomic_load(&ran) == JOBS, "destroy drains the queue");
        }
        if (cycle == 0)
            baseline = SDL_GetNumAllocations();
    }
    Test_Check(SDL_GetNumAllocations() == baseline, "no SDL allocation outlives its pool");
}

enum { ROUNDS = 100, WAITERS = 4 };

typedef struct {
    Sys_Fence request;
    Sys_Fence reply;
    uint64_t data;
    uint64_t echo;
} PingPong;

static int pong(void *context) {
    PingPong *pair = context;
    for (uint64_t round = 1; round <= ROUNDS; ++round) {
        Sys_FenceWait(&pair->request, round);
        pair->echo = pair->data * 3u + round;
        Sys_FenceSignal(&pair->reply, round);
    }
    return ROUNDS;
}

/* Wait, signal and reset: a fence only rises, so a reset is a close and a fresh init over poisoned
 * storage. */
static uint64_t fence_cycles(int fill) {
    enum { RESETS = 4 };
    uint64_t digest = DET_DIGEST_SEED;
    PingPong *pair = det_poisoned(sizeof *pair, fill);
    for (int reset = 0; reset < RESETS; ++reset) {
        memset(pair, fill, sizeof *pair);
        Test_Check(Sys_FenceInit(&pair->request, 0) && Sys_FenceInit(&pair->reply, 0),
                   "fences start");
        Test_Check(Sys_FenceValue(&pair->reply) == 0, "a reset fence starts over");
        Sys_Thread *thread = Sys_ThreadStart("det-pong", pong, pair);
        Test_Check(thread != NULL, "the peer starts");
        for (uint64_t round = 1; round <= ROUNDS; ++round) {
            pair->data = round * 7u + (uint64_t)reset;
            Sys_FenceSignal(&pair->request, round);
            Sys_FenceWait(&pair->reply, round);
            digest = det_digest_u64(digest, pair->echo);
        }
        Test_Check(Sys_ThreadJoin(thread) == ROUNDS, "the peer ran every round");
        Sys_FenceSignal(&pair->reply, 1);
        Test_Check(Sys_FenceValue(&pair->reply) == ROUNDS, "a lower signal changes nothing");
        digest = det_digest_u64(digest, Sys_FenceValue(&pair->request));
        Sys_FenceClose(&pair->reply);
        Sys_FenceClose(&pair->request);
    }
    free(pair);
    return digest;
}

typedef struct {
    Sys_Fence *fence;
    uint64_t value;
} Waiter;

static int wait_for_value(void *context) {
    const Waiter *waiter = context;
    Sys_FenceWait(waiter->fence, waiter->value);
    return Sys_FenceReached(waiter->fence, waiter->value) ? 1 : 0;
}

static void one_signal_wakes_every_waiter(void) {
    Sys_Fence fence;
    Test_Check(Sys_FenceInit(&fence, 5), "the fence starts at its value");
    Test_Check(Sys_FenceWaitFor(&fence, 5, 0), "a reached value needs no wait");
    Test_Check(!Sys_FenceWaitFor(&fence, 6, 0) && !Sys_FenceWaitFor(&fence, 6, 1),
               "an unreached value times out");
    Waiter waiters[WAITERS];
    Sys_Thread *threads[WAITERS];
    for (int i = 0; i < WAITERS; ++i) {
        waiters[i] = (Waiter){&fence, 6u + (uint64_t)i};
        threads[i] = Sys_ThreadStart("det-wait", wait_for_value, &waiters[i]);
        Test_Check(threads[i] != NULL, "a waiter starts");
    }
    Sys_FenceSignal(&fence, 6u + WAITERS);
    for (int i = 0; i < WAITERS; ++i)
        Test_Check(Sys_ThreadJoin(threads[i]) == 1, "a waiter woke with its value reached");
    Sys_FenceClose(&fence);
}

enum { PRODUCERS = 4, CONSUMERS = 4, PER_PRODUCER = 500, SLOTS = 3 };

typedef struct {
    Sys_Mutex *mutex;
    Sys_Cond *not_full;
    Sys_Cond *not_empty;
    uint64_t ring[SLOTS];
    size_t head, count;
    uint64_t taken, sum;
} Buffer;

typedef struct {
    Buffer *buffer;
    uint64_t first;
} Producer;

static int produce(void *context) {
    const Producer *producer = context;
    Buffer *buffer = producer->buffer;
    for (uint64_t i = 0; i < PER_PRODUCER; ++i) {
        Sys_MutexLock(buffer->mutex);
        while (buffer->count == SLOTS)
            Sys_CondWait(buffer->not_full, buffer->mutex);
        buffer->ring[(buffer->head + buffer->count) % SLOTS] = producer->first + i;
        buffer->count++;
        Sys_CondSignal(buffer->not_empty);
        Sys_MutexUnlock(buffer->mutex);
    }
    return 0;
}

static int consume(void *context) {
    Buffer *buffer = context;
    const uint64_t total = (uint64_t)PRODUCERS * PER_PRODUCER;
    for (;;) {
        Sys_MutexLock(buffer->mutex);
        while (!buffer->count && buffer->taken < total)
            Sys_CondWait(buffer->not_empty, buffer->mutex);
        if (!buffer->count) {
            Sys_MutexUnlock(buffer->mutex);
            return 0;
        }
        buffer->sum += buffer->ring[buffer->head];
        buffer->head = (buffer->head + 1) % SLOTS;
        buffer->count--;
        if (++buffer->taken == total)
            Sys_CondBroadcast(buffer->not_empty);
        Sys_CondSignal(buffer->not_full);
        Sys_MutexUnlock(buffer->mutex);
    }
}

/* Many producers and consumers over a ring far smaller than the work. */
static uint64_t bounded_buffer(int fill) {
    Buffer *buffer = det_poisoned(sizeof *buffer, fill);
    *buffer = (Buffer){
        .mutex = Sys_MutexCreate(), .not_full = Sys_CondCreate(), .not_empty = Sys_CondCreate()};
    Test_Check(buffer->mutex && buffer->not_full && buffer->not_empty, "the buffer starts");
    Producer producers[PRODUCERS];
    Sys_Thread *threads[PRODUCERS + CONSUMERS];
    for (int i = 0; i < CONSUMERS; ++i)
        threads[i] = Sys_ThreadStart("det-take", consume, buffer);
    for (int i = 0; i < PRODUCERS; ++i) {
        producers[i] = (Producer){buffer, (uint64_t)i * PER_PRODUCER};
        threads[CONSUMERS + i] = Sys_ThreadStart("det-put", produce, &producers[i]);
    }
    for (int i = 0; i < PRODUCERS + CONSUMERS; ++i) {
        Test_Check(threads[i] != NULL, "a buffer thread started");
        (void)Sys_ThreadJoin(threads[i]);
    }
    const uint64_t total = (uint64_t)PRODUCERS * PER_PRODUCER;
    Test_Check(buffer->taken == total && buffer->sum == total * (total - 1) / 2,
               "each value is taken once");
    const uint64_t digest =
        det_digest_u64(det_digest_u64(DET_DIGEST_SEED, buffer->taken), buffer->sum);
    Sys_CondDestroy(buffer->not_empty);
    Sys_CondDestroy(buffer->not_full);
    Sys_MutexDestroy(buffer->mutex);
    free(buffer);
    return digest;
}

static void timed_waits_and_clocks(void) {
    Sys_Mutex *mutex = Sys_MutexCreate();
    Sys_Cond *cond = Sys_CondCreate();
    Test_Check(mutex && cond, "the timed wait starts");
    Sys_MutexLock(mutex);
    bool timed_out = false;
    for (int attempt = 0; attempt < 100 && !timed_out; ++attempt)
        timed_out = !Sys_CondWaitFor(cond, mutex, 1); /* a wake may be spurious */
    Sys_MutexUnlock(mutex);
    Test_Check(timed_out, "an unsignalled condition times out");
    Sys_CondDestroy(cond);
    Sys_MutexDestroy(mutex);

    const uint64_t thread_clock = Sys_ThreadClock();
    const uint64_t start = Sys_Nanoseconds();
    const uint64_t deadline = start + UINT64_C(2000000);
    Sys_SleepUntil(deadline);
    const uint64_t woke = Sys_Nanoseconds();
    Test_Check(woke >= deadline, "a sleep never ends before its deadline");
    Sys_SleepUntil(start);
    Test_Check(Sys_Nanoseconds() >= woke, "a past deadline returns and the clock never goes back");
    Test_Check(Sys_ThreadClock() > thread_clock, "the thread clock advances");
}

/* Two fresh runs over differently poisoned memory give the same bits at every worker count. */
static void poison_matrix(void) {
    for (size_t i = 0; i < WORKER_COUNTS; ++i) {
        const unsigned workers = worker_counts[i];
        Test_Check(run_batch(workers, 0, DET_POISON_A, false) ==
                       run_batch(workers, 0, DET_POISON_B, false),
                   "a flat batch does not depend on old memory");
        Test_Check(run_batch(workers, 2, DET_POISON_A, true) ==
                       run_batch(workers, 2, DET_POISON_B, true),
                   "a nested batch does not depend on old memory");
    }
    Test_Check(fence_cycles(DET_POISON_A) == fence_cycles(DET_POISON_B),
               "fence cycles do not depend on old memory");
    Test_Check(bounded_buffer(DET_POISON_A) == bounded_buffer(DET_POISON_B),
               "the bounded buffer does not depend on old memory");
}

int main(int argc, char **argv) {
    Test_Check(argc == 2, "one group is named: jobs, lifecycle or matrix");
    if (strcmp(argv[1], "jobs") == 0) {
        serial_and_parallel_agree();
        empty_batches();
        full_queue_pushes_back(1);
        full_queue_pushes_back(2);
        full_queue_pushes_back(4);
        full_queue_pushes_back(8);
        cycles_leak_nothing();
    } else if (strcmp(argv[1], "lifecycle") == 0) {
        (void)fence_cycles(DET_POISON_A);
        one_signal_wakes_every_waiter();
        (void)bounded_buffer(DET_POISON_A);
        timed_waits_and_clocks();
    } else {
        Test_Check(strcmp(argv[1], "matrix") == 0, "the group is known");
        poison_matrix();
    }
    return 0;
}
