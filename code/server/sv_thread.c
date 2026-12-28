/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The threads, mutexes and conditions of sys_thread.h on POSIX, for the worker pool of the
 * dedicated server. The game has them from SDL (sys_thread.c). A server links no SDL: the call
 * table of SDL names every SDL function, so a single call to it brings the window, GPU and sound
 * drivers into the program. The fences and the timed wait of sys_thread.h are not here because
 * nothing in a server uses them.
 */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "sys/sys_thread.h"

struct Sys_Thread {
    pthread_t id;
    Sys_ThreadFn run;
    void *context;
    int answer;
};
struct Sys_Mutex {
    pthread_mutex_t lock;
};
struct Sys_Cond {
    pthread_cond_t wake;
};

/**
 * Stops the program on a lock call that can only fail through a defect of the caller.
 *
 * @param status What the call returned.
 */
static void must(int status) {
    if (status != 0)
        abort();
}

/**
 * Runs the body of a thread and keeps its answer for the join.
 *
 * @param record The thread.
 * @return Null.
 */
static void *thread_main(void *record) {
    Sys_Thread *thread = record;
    thread->answer = thread->run(thread->context);
    return nullptr;
}

/**
 * Starts a joinable thread.
 *
 * @param name Not read.
 * @param run The body.
 * @param context Passed to run.
 * @return The thread, or null without a body or when the system refused it.
 */
Sys_Thread *Sys_ThreadStart(const char *name, Sys_ThreadFn run, void *context) {
    Sys_Thread *thread = run ? malloc(sizeof *thread) : nullptr;
    if (!thread)
        return nullptr;
    *thread = (Sys_Thread){.run = run, .context = context};
    if (pthread_create(&thread->id, nullptr, thread_main, thread) == 0)
        return thread;
    free(thread);
    return nullptr;
}

/**
 * Waits for a thread to end and frees it.
 *
 * @param thread The thread, may be null.
 * @return What its body returned, 0 for null.
 */
int Sys_ThreadJoin(Sys_Thread *thread) {
    if (!thread)
        return 0;
    must(pthread_join(thread->id, nullptr));
    const int answer = thread->answer;
    free(thread);
    return answer;
}

/**
 * Names the calling thread.
 *
 * @return A number unique among live threads.
 */
uint64_t Sys_ThreadCurrent(void) {
    return (uint64_t)pthread_self();
}

/**
 * Counts the processors that are up.
 *
 * @return The count, at least 1.
 */
unsigned Sys_CpuCount(void) {
    const long count = sysconf(_SC_NPROCESSORS_ONLN);
    return count > 0 ? (unsigned)count : 1u;
}

/**
 * Reads the monotonic clock.
 *
 * @return Nanoseconds from an arbitrary start.
 */
uint64_t Sys_ThreadClock(void) {
    struct timespec now;
    must(clock_gettime(CLOCK_MONOTONIC, &now));
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
}

/**
 * Makes a mutex.
 *
 * @return The mutex, or null when the system refused it.
 */
Sys_Mutex *Sys_MutexCreate(void) {
    Sys_Mutex *mutex = malloc(sizeof *mutex);
    if (mutex && pthread_mutex_init(&mutex->lock, nullptr) != 0) {
        free(mutex);
        return nullptr;
    }
    return mutex;
}

/**
 * Destroys a mutex that no thread holds.
 *
 * @param mutex The mutex, may be null.
 */
void Sys_MutexDestroy(Sys_Mutex *mutex) {
    if (!mutex)
        return;
    must(pthread_mutex_destroy(&mutex->lock));
    free(mutex);
}

/**
 * Takes a mutex, blocking while another thread holds it.
 *
 * @param mutex The mutex.
 */
void Sys_MutexLock(Sys_Mutex *mutex) {
    must(pthread_mutex_lock(&mutex->lock));
}

/**
 * Gives back a mutex the caller holds.
 *
 * @param mutex The mutex.
 */
void Sys_MutexUnlock(Sys_Mutex *mutex) {
    must(pthread_mutex_unlock(&mutex->lock));
}

/**
 * Makes a condition.
 *
 * @return The condition, or null when the system refused it.
 */
Sys_Cond *Sys_CondCreate(void) {
    Sys_Cond *cond = malloc(sizeof *cond);
    if (cond && pthread_cond_init(&cond->wake, nullptr) != 0) {
        free(cond);
        return nullptr;
    }
    return cond;
}

/**
 * Destroys a condition that no thread waits on.
 *
 * @param cond The condition, may be null.
 */
void Sys_CondDestroy(Sys_Cond *cond) {
    if (!cond)
        return;
    must(pthread_cond_destroy(&cond->wake));
    free(cond);
}

/**
 * Sleeps on a condition with its mutex given back.
 *
 * @param cond The condition.
 * @param mutex The mutex the caller holds, held again on return.
 */
void Sys_CondWait(Sys_Cond *cond, Sys_Mutex *mutex) {
    must(pthread_cond_wait(&cond->wake, &mutex->lock));
}

/**
 * Wakes one waiter of a condition.
 *
 * @param cond The condition.
 */
void Sys_CondSignal(Sys_Cond *cond) {
    must(pthread_cond_signal(&cond->wake));
}

/**
 * Wakes every waiter of a condition.
 *
 * @param cond The condition.
 */
void Sys_CondBroadcast(Sys_Cond *cond) {
    must(pthread_cond_broadcast(&cond->wake));
}
