/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_thread.h"
#include <SDL3/SDL.h>

/* The one file that names the platform thread API. SDL's threads, mutexes and conditions cover every platform the
 * game ships on, so this is a thin typed wrapper and the rest of the engine sees only the Sys_ names. */

struct Sys_Thread {
    SDL_Thread *thread;
};
struct Sys_Mutex {
    SDL_Mutex *mutex;
};
struct Sys_Cond {
    SDL_Condition *cond;
};

/**
 * Starts a joinable OS thread.
 *
 * @param name The thread's name for debuggers, copied.
 * @param run The thread's body.
 * @param context Passed to run.
 * @return The thread, or NULL when run is NULL or the OS refused.
 */
Sys_Thread *Sys_ThreadStart(const char *name, Sys_ThreadFn run, void *context) {
    if (!run)
        return NULL;
    Sys_Thread *thread = SDL_calloc(1, sizeof *thread);
    if (!thread)
        return NULL;
    thread->thread = SDL_CreateThread((SDL_ThreadFunction)run, name ? name : "sys-thread", context);
    if (!thread->thread) {
        SDL_free(thread);
        return NULL;
    }
    return thread;
}

/**
 * Waits for a thread to end and frees it.
 *
 * @param thread The thread, may be NULL.
 * @return What the thread's body returned, 0 for NULL.
 */
int Sys_ThreadJoin(Sys_Thread *thread) {
    if (!thread)
        return 0;
    int status = 0;
    SDL_WaitThread(thread->thread, &status);
    SDL_free(thread);
    return status;
}

/**
 * Identifies the calling thread.
 *
 * @return An identifier unique among live threads.
 */
uint64_t Sys_ThreadCurrent(void) {
    return (uint64_t)SDL_GetCurrentThreadID();
}

/**
 * Counts the logical processors.
 *
 * @return The count the OS reports, at least 1.
 */
unsigned Sys_CpuCount(void) {
    const int count = SDL_GetNumLogicalCPUCores();
    return count > 0 ? (unsigned)count : 1u;
}

/**
 * Reads the monotonic clock.
 *
 * @return Nanoseconds from an arbitrary start.
 */
uint64_t Sys_ThreadClock(void) {
    return SDL_GetTicksNS();
}

/**
 * Creates a mutex.
 *
 * @return The mutex, or NULL when the OS refused.
 */
Sys_Mutex *Sys_MutexCreate(void) {
    Sys_Mutex *mutex = SDL_calloc(1, sizeof *mutex);
    if (!mutex)
        return NULL;
    mutex->mutex = SDL_CreateMutex();
    if (!mutex->mutex) {
        SDL_free(mutex);
        return NULL;
    }
    return mutex;
}

/**
 * Destroys a mutex no thread holds.
 *
 * @param mutex The mutex, may be NULL.
 */
void Sys_MutexDestroy(Sys_Mutex *mutex) {
    if (!mutex)
        return;
    SDL_DestroyMutex(mutex->mutex);
    SDL_free(mutex);
}

/**
 * Takes a mutex, blocking while another thread holds it.
 *
 * @param mutex The mutex.
 */
void Sys_MutexLock(Sys_Mutex *mutex) {
    SDL_LockMutex(mutex->mutex);
}

/**
 * Releases a mutex the caller holds.
 *
 * @param mutex The mutex.
 */
void Sys_MutexUnlock(Sys_Mutex *mutex) {
    SDL_UnlockMutex(mutex->mutex);
}

/**
 * Creates a condition.
 *
 * @return The condition, or NULL when the OS refused.
 */
Sys_Cond *Sys_CondCreate(void) {
    Sys_Cond *cond = SDL_calloc(1, sizeof *cond);
    if (!cond)
        return NULL;
    cond->cond = SDL_CreateCondition();
    if (!cond->cond) {
        SDL_free(cond);
        return NULL;
    }
    return cond;
}

/**
 * Destroys a condition no thread waits on.
 *
 * @param cond The condition, may be NULL.
 */
void Sys_CondDestroy(Sys_Cond *cond) {
    if (!cond)
        return;
    SDL_DestroyCondition(cond->cond);
    SDL_free(cond);
}

/**
 * Sleeps on a condition with its mutex released.
 *
 * @param cond The condition.
 * @param mutex The mutex the caller holds, held again on return.
 */
void Sys_CondWait(Sys_Cond *cond, Sys_Mutex *mutex) {
    SDL_WaitCondition(cond->cond, mutex->mutex);
}

/**
 * Sleeps on a condition for at most a time.
 *
 * @param cond The condition.
 * @param mutex The mutex the caller holds, held again on return.
 * @param milliseconds The longest sleep.
 * @return False when the time ran out.
 */
bool Sys_CondWaitFor(Sys_Cond *cond, Sys_Mutex *mutex, uint32_t milliseconds) {
    const Sint32 limit = milliseconds > (uint32_t)SDL_MAX_SINT32 ? SDL_MAX_SINT32 : (Sint32)milliseconds;
    return SDL_WaitConditionTimeout(cond->cond, mutex->mutex, limit);
}

/**
 * Wakes one waiter of a condition.
 *
 * @param cond The condition.
 */
void Sys_CondSignal(Sys_Cond *cond) {
    SDL_SignalCondition(cond->cond);
}

/**
 * Wakes every waiter of a condition.
 *
 * @param cond The condition.
 */
void Sys_CondBroadcast(Sys_Cond *cond) {
    SDL_BroadcastCondition(cond->cond);
}

/**
 * Starts a completion fence.
 *
 * @param fence The fence.
 * @param value The value it starts at.
 * @return False, with nothing held, for a NULL fence or when the OS gave no mutex or condition.
 */
bool Sys_FenceInit(Sys_Fence *fence, uint64_t value) {
    if (!fence)
        return false;
    atomic_init(&fence->completed, value);
    fence->mutex = Sys_MutexCreate();
    fence->cond = Sys_CondCreate();
    if (fence->mutex && fence->cond)
        return true;
    Sys_FenceClose(fence);
    return false;
}

/**
 * Releases a fence no thread waits on.
 *
 * @param fence The fence, may be NULL.
 */
void Sys_FenceClose(Sys_Fence *fence) {
    if (!fence)
        return;
    Sys_CondDestroy(fence->cond);
    Sys_MutexDestroy(fence->mutex);
    fence->cond = NULL;
    fence->mutex = NULL;
}

/**
 * Raises a fence's completed value and wakes its waiters.
 *
 * @param fence The fence.
 * @param value The value of the finished work.
 */
void Sys_FenceSignal(Sys_Fence *fence, uint64_t value) {
    uint64_t seen = atomic_load_explicit(&fence->completed, memory_order_relaxed);
    while (seen < value && !atomic_compare_exchange_weak_explicit(&fence->completed, &seen, value,
                                                                  memory_order_release, memory_order_relaxed)) {
    }
    if (seen >= value)
        return;
    /* Taking the mutex orders the raise before any waiter's check, so a waiter that saw the old value is asleep
     * on the condition by now and this broadcast reaches it. */
    Sys_MutexLock(fence->mutex);
    Sys_CondBroadcast(fence->cond);
    Sys_MutexUnlock(fence->mutex);
}

/**
 * Reads a fence's completed value without a lock.
 *
 * @param fence The fence.
 * @return The completed value.
 */
uint64_t Sys_FenceValue(const Sys_Fence *fence) {
    return atomic_load_explicit(&fence->completed, memory_order_acquire);
}

/**
 * Tells whether a fence reached a value.
 *
 * @param fence The fence.
 * @param value The value waited for.
 * @return True when the completed value is at least value.
 */
bool Sys_FenceReached(const Sys_Fence *fence, uint64_t value) {
    return Sys_FenceValue(fence) >= value;
}

/**
 * Blocks until a fence reaches a value.
 *
 * @param fence The fence.
 * @param value The value waited for.
 */
void Sys_FenceWait(Sys_Fence *fence, uint64_t value) {
    if (Sys_FenceReached(fence, value))
        return;
    Sys_MutexLock(fence->mutex);
    while (!Sys_FenceReached(fence, value))
        Sys_CondWait(fence->cond, fence->mutex);
    Sys_MutexUnlock(fence->mutex);
}

/**
 * Blocks until a fence reaches a value or a time runs out.
 *
 * @param fence The fence.
 * @param value The value waited for.
 * @param milliseconds The longest wait.
 * @return False when the time ran out first.
 */
bool Sys_FenceWaitFor(Sys_Fence *fence, uint64_t value, uint32_t milliseconds) {
    if (Sys_FenceReached(fence, value))
        return true;
    /* In nanoseconds: a millisecond clock ends a wait up to a millisecond early after a wake. */
    const uint64_t deadline = SDL_GetTicksNS() + (uint64_t)milliseconds * 1000000u;
    Sys_MutexLock(fence->mutex);
    bool reached;
    while (!(reached = Sys_FenceReached(fence, value))) {
        const uint64_t now = SDL_GetTicksNS();
        if (now >= deadline)
            break;
        (void)Sys_CondWaitFor(fence->cond, fence->mutex, (uint32_t)((deadline - now + 999999u) / 1000000u));
    }
    Sys_MutexUnlock(fence->mutex);
    return reached;
}
