/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_THREAD_H
#define SYS_THREAD_H
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The OS threading primitives every engine thread is built from: a joinable thread, a mutex, a condition and a
 * completion fence. The engine names no platform thread API outside sys_thread.c, so the job pool (sys_jobs.h), the
 * render queue (renderer/r_framequeue.h), the audio thread (audio/s_thread.h) and the simulation coordinator
 * (qcommon/com_simloop.h) run on any platform this one file runs on.
 *
 * Every object is created and destroyed by its owner. A create returns NULL when the OS has no thread or memory left,
 * and a destroy takes NULL. */

typedef struct Sys_Thread Sys_Thread;
typedef struct Sys_Mutex Sys_Mutex;
typedef struct Sys_Cond Sys_Cond;

/* The body of a thread. Its return value is what Sys_ThreadJoin answers. */
typedef int (*Sys_ThreadFn)(void *context);

/* Starts a thread running run(context). The name shows in debuggers and profilers and is copied. */
Sys_Thread *Sys_ThreadStart(const char *name, Sys_ThreadFn run, void *context);
/* Waits for the thread to end, frees it and answers what its body returned. NULL answers 0. */
int Sys_ThreadJoin(Sys_Thread *thread);
/* An identifier of the calling thread, unique among live threads. */
uint64_t Sys_ThreadCurrent(void);
/* Logical processors the OS reports, at least 1. */
unsigned Sys_CpuCount(void);
/* The monotonic clock engine threads pace by, in nanoseconds from an arbitrary start. */
uint64_t Sys_ThreadClock(void);

Sys_Mutex *Sys_MutexCreate(void);
void Sys_MutexDestroy(Sys_Mutex *mutex);
void Sys_MutexLock(Sys_Mutex *mutex);
void Sys_MutexUnlock(Sys_Mutex *mutex);

Sys_Cond *Sys_CondCreate(void);
void Sys_CondDestroy(Sys_Cond *cond);
/* Releases the mutex, sleeps until signalled and takes the mutex back. A wake may be spurious: wait in a loop on the
 * condition the mutex guards. */
void Sys_CondWait(Sys_Cond *cond, Sys_Mutex *mutex);
/* As Sys_CondWait for at most milliseconds. False when the time ran out. */
bool Sys_CondWaitFor(Sys_Cond *cond, Sys_Mutex *mutex, uint32_t milliseconds);
void Sys_CondSignal(Sys_Cond *cond);
void Sys_CondBroadcast(Sys_Cond *cond);

/* A completion fence: a timeline value that only rises. A producer signals the value of the work it finished, a
 * consumer waits for the value of the work it needs. Reading the value takes no lock. A zeroed fence is not ready:
 * Sys_FenceInit it first. */
typedef struct {
    _Atomic uint64_t completed;
    Sys_Mutex *mutex;
    Sys_Cond *cond;
} Sys_Fence;

/* Starts the fence at value. False, with nothing held, when the OS gives no mutex or condition. */
bool Sys_FenceInit(Sys_Fence *fence, uint64_t value);
void Sys_FenceClose(Sys_Fence *fence);
/* Raises the completed value to value and wakes every waiter. A value at or below the current one changes nothing. */
void Sys_FenceSignal(Sys_Fence *fence, uint64_t value);
uint64_t Sys_FenceValue(const Sys_Fence *fence);
bool Sys_FenceReached(const Sys_Fence *fence, uint64_t value);
/* Blocks until the completed value is at least value. */
void Sys_FenceWait(Sys_Fence *fence, uint64_t value);
/* As Sys_FenceWait for at most milliseconds. False when the time ran out first. */
bool Sys_FenceWaitFor(Sys_Fence *fence, uint64_t value, uint32_t milliseconds);
#endif
