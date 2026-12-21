/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "audio/s_thread.h"
#include "sys/sys_thread.h"
#include <stdlib.h>
#include <string.h>

/* The audio thread paces by absolute deadlines: period n is due at start + n * period, so wake jitter never adds up.
 * A wake more than S_LATE_PERIODS behind (a suspended process, a debugger stop) moves the deadline to now instead of
 * mixing the missed periods back to back. The sleep is a timed wait on a condition, so S_ThreadStop wakes the thread at
 * once. Counters each have one writer, so relaxed atomics keep them exact. */

enum { S_LATE_PERIODS = 4, NS_PER_MS = 1000000 };

struct S_Thread {
    S_ThreadConfig config;
    S_CommandRing ring;
    Sys_Thread *thread;
    Sys_Mutex *mutex;
    Sys_Cond *wake;
    _Atomic bool stopping;
    _Atomic uint64_t posted, refused, applied, periods, late;
};

/**
 * Starts an empty ring.
 *
 * @param ring The ring.
 * @param capacity The records it holds, rounded up to a power of two of at least 2.
 * @return False when the capacity overflows or memory ran out.
 */
bool S_CommandRingInit(S_CommandRing *ring, size_t capacity) {
    size_t size = 2;
    while (size < capacity) {
        if (size > SIZE_MAX / 2 / sizeof(S_Command))
            return false;
        size *= 2;
    }
    ring->slots = calloc(size, sizeof *ring->slots);
    if (!ring->slots)
        return false;
    ring->mask = size - 1;
    atomic_init(&ring->head, 0);
    atomic_init(&ring->tail, 0);
    return true;
}

/**
 * Releases a ring's records.
 *
 * @param ring The ring.
 */
void S_CommandRingFree(S_CommandRing *ring) {
    free(ring->slots);
    ring->slots = NULL;
    ring->mask = 0;
}

/**
 * Pushes a record from the producer.
 *
 * @param ring The ring.
 * @param command The record, copied.
 * @return False, with nothing written, when the ring is full.
 */
bool S_CommandRingPush(S_CommandRing *ring, const S_Command *command) {
    const size_t tail = atomic_load_explicit(&ring->tail, memory_order_relaxed);
    const size_t head = atomic_load_explicit(&ring->head, memory_order_acquire);
    if (tail - head > ring->mask)
        return false;
    ring->slots[tail & ring->mask] = *command;
    atomic_store_explicit(&ring->tail, tail + 1, memory_order_release);
    return true;
}

/**
 * Pops a record on the consumer.
 *
 * @param ring The ring.
 * @param command Receives the record.
 * @return False when the ring is empty.
 */
bool S_CommandRingPop(S_CommandRing *ring, S_Command *command) {
    const size_t head = atomic_load_explicit(&ring->head, memory_order_relaxed);
    const size_t tail = atomic_load_explicit(&ring->tail, memory_order_acquire);
    if (head == tail)
        return false;
    *command = ring->slots[head & ring->mask];
    atomic_store_explicit(&ring->head, head + 1, memory_order_release);
    return true;
}

/**
 * Counts the records waiting.
 *
 * @param ring The ring.
 * @return Records pushed and not popped, exact on either side's own thread.
 */
size_t S_CommandRingCount(const S_CommandRing *ring) {
    const size_t tail = atomic_load_explicit(&ring->tail, memory_order_acquire);
    const size_t head = atomic_load_explicit(&ring->head, memory_order_acquire);
    return tail - head;
}

/**
 * Gives a ring's size.
 *
 * @param ring The ring.
 * @return The records it holds at once.
 */
size_t S_CommandRingCapacity(const S_CommandRing *ring) {
    return ring->mask + 1;
}

/**
 * Applies every posted command and mixes one period, on the audio side.
 *
 * @param thread The seam.
 */
static void run_period(S_Thread *thread) {
    S_Command command;
    uint64_t applied = 0;
    while (S_CommandRingPop(&thread->ring, &command)) {
        if (thread->config.apply)
            thread->config.apply(thread->config.context, &command);
        applied++;
    }
    if (applied)
        atomic_fetch_add_explicit(&thread->applied, applied, memory_order_relaxed);
    const uint64_t period = atomic_load_explicit(&thread->periods, memory_order_relaxed);
    thread->config.mix(thread->config.context, period);
    atomic_store_explicit(&thread->periods, period + 1, memory_order_relaxed);
}

/**
 * The body of the audio thread: a period at each deadline until stopped.
 *
 * @param context The seam.
 * @return 0.
 */
static int audio_main(void *context) {
    S_Thread *thread = context;
    const uint64_t period_ns = thread->config.period_ns;
    uint64_t deadline = Sys_ThreadClock();
    while (!atomic_load_explicit(&thread->stopping, memory_order_acquire)) {
        run_period(thread);
        deadline += period_ns;
        Sys_MutexLock(thread->mutex);
        for (;;) {
            if (atomic_load_explicit(&thread->stopping, memory_order_acquire))
                break;
            const uint64_t now = Sys_ThreadClock();
            if (now >= deadline) {
                if (now - deadline > S_LATE_PERIODS * period_ns) {
                    atomic_fetch_add_explicit(&thread->late, 1, memory_order_relaxed);
                    deadline = now;
                }
                break;
            }
            const uint64_t wait_ms = (deadline - now + NS_PER_MS - 1) / NS_PER_MS;
            (void)Sys_CondWaitFor(thread->wake, thread->mutex, (uint32_t)wait_ms);
        }
        Sys_MutexUnlock(thread->mutex);
    }
    /* What was posted before the stop still reaches the mixer. */
    S_Command command;
    while (S_CommandRingPop(&thread->ring, &command)) {
        if (thread->config.apply)
            thread->config.apply(thread->config.context, &command);
        atomic_fetch_add_explicit(&thread->applied, 1, memory_order_relaxed);
    }
    return 0;
}

/**
 * Starts the audio seam.
 *
 * @param config The callbacks, period, ring size and mode, copied.
 * @return The seam, or NULL for a missing mix, a period under 1 ms, no thread or no memory.
 */
S_Thread *S_ThreadStart(const S_ThreadConfig *config) {
    if (!config || !config->mix || config->period_ns < NS_PER_MS)
        return NULL;
    S_Thread *thread = calloc(1, sizeof *thread);
    if (!thread)
        return NULL;
    thread->config = *config;
    if (!S_CommandRingInit(&thread->ring, config->command_capacity ? config->command_capacity
                                                                     : S_THREAD_DEFAULT_COMMANDS)) {
        free(thread);
        return NULL;
    }
    atomic_init(&thread->stopping, false);
    if (config->threaded) {
        thread->mutex = Sys_MutexCreate();
        thread->wake = Sys_CondCreate();
        thread->thread = thread->mutex && thread->wake ? Sys_ThreadStart("audio-mix", audio_main, thread) : NULL;
        if (!thread->thread) {
            Sys_CondDestroy(thread->wake);
            Sys_MutexDestroy(thread->mutex);
            S_CommandRingFree(&thread->ring);
            free(thread);
            return NULL;
        }
    }
    return thread;
}

/**
 * Stops the audio thread and frees the seam.
 *
 * @param thread The seam, may be NULL.
 */
void S_ThreadStop(S_Thread *thread) {
    if (!thread)
        return;
    if (thread->thread) {
        Sys_MutexLock(thread->mutex);
        atomic_store_explicit(&thread->stopping, true, memory_order_release);
        Sys_CondSignal(thread->wake);
        Sys_MutexUnlock(thread->mutex);
        (void)Sys_ThreadJoin(thread->thread);
    }
    Sys_CondDestroy(thread->wake);
    Sys_MutexDestroy(thread->mutex);
    S_CommandRingFree(&thread->ring);
    free(thread);
}

/**
 * Tells whether the seam runs its own OS thread.
 *
 * @param thread The seam.
 * @return True for s_threaded.
 */
bool S_ThreadIsThreaded(const S_Thread *thread) {
    return thread->thread != NULL;
}

/**
 * Posts a command from the game side without blocking.
 *
 * @param thread The seam.
 * @param command The command, copied.
 * @return False when the ring is full.
 */
bool S_ThreadPost(S_Thread *thread, const S_Command *command) {
    if (!S_CommandRingPush(&thread->ring, command)) {
        atomic_fetch_add_explicit(&thread->refused, 1, memory_order_relaxed);
        return false;
    }
    atomic_fetch_add_explicit(&thread->posted, 1, memory_order_relaxed);
    return true;
}

/**
 * Posts a command built from its parts.
 *
 * @param thread The seam.
 * @param kind The mixer's command kind.
 * @param tick The simulation tick it belongs to.
 * @param payload The payload, may be NULL when size is 0.
 * @param size The payload's bytes, at most S_COMMAND_PAYLOAD.
 * @return False for a payload too large or a full ring.
 */
bool S_ThreadPostData(S_Thread *thread, uint32_t kind, uint64_t tick, const void *payload, size_t size) {
    if (size > S_COMMAND_PAYLOAD || (size && !payload))
        return false;
    S_Command command = {.kind = kind, .size = (uint32_t)size, .tick = tick};
    if (size)
        memcpy(command.payload, payload, size);
    return S_ThreadPost(thread, &command);
}

/**
 * Runs one period on the caller when the seam has no thread.
 *
 * @param thread The seam.
 */
void S_ThreadPump(S_Thread *thread) {
    if (!thread->thread)
        run_period(thread);
}

/**
 * Reads the seam's counters.
 *
 * @param thread The seam.
 * @return A copy of the counters.
 */
S_ThreadStats S_ThreadGetStats(const S_Thread *thread) {
    return (S_ThreadStats){
        .posted = atomic_load_explicit(&thread->posted, memory_order_relaxed),
        .refused = atomic_load_explicit(&thread->refused, memory_order_relaxed),
        .applied = atomic_load_explicit(&thread->applied, memory_order_relaxed),
        .periods = atomic_load_explicit(&thread->periods, memory_order_relaxed),
        .late = atomic_load_explicit(&thread->late, memory_order_relaxed),
    };
}
