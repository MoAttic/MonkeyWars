/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_thread.h"
#include "test_check.h"

/* The primitives: a thread's return value, a mutex that serializes an unatomic counter, a condition handoff and the
 * completion fence's monotonic value, timed wait and cross thread signal. */

enum { INCREMENTS = 20000, THREADS = 4 };

typedef struct {
    Sys_Mutex *mutex;
    long counter;
} Shared;

static int returns_argument(void *context) {
    return *(int *)context;
}

static int add_locked(void *context) {
    Shared *shared = context;
    for (int i = 0; i < INCREMENTS; ++i) {
        Sys_MutexLock(shared->mutex);
        shared->counter++;
        Sys_MutexUnlock(shared->mutex);
    }
    return 0;
}

typedef struct {
    Sys_Mutex *mutex;
    Sys_Cond *cond;
    int stage;
} Handoff;

static int answer_handoff(void *context) {
    Handoff *handoff = context;
    Sys_MutexLock(handoff->mutex);
    while (handoff->stage != 1)
        Sys_CondWait(handoff->cond, handoff->mutex);
    handoff->stage = 2;
    Sys_CondSignal(handoff->cond);
    Sys_MutexUnlock(handoff->mutex);
    return 0;
}

static int signal_fence(void *context) {
    Sys_Fence *fence = context;
    for (uint64_t value = 1; value <= 100; ++value)
        Sys_FenceSignal(fence, value);
    return 0;
}

int main(void) {
    Test_Check(Sys_CpuCount() >= 1, "at least one processor");
    Test_Check(Sys_ThreadStart("none", NULL, NULL) == NULL, "a thread needs a body");
    Test_Check(Sys_ThreadJoin(NULL) == 0, "joining NULL answers 0");
    Sys_MutexDestroy(NULL);
    Sys_CondDestroy(NULL);

    int answer = 42;
    Sys_Thread *thread = Sys_ThreadStart("answer", returns_argument, &answer);
    Test_Check(thread != NULL, "thread starts");
    Test_Check(Sys_ThreadJoin(thread) == 42, "join answers the body's return value");

    Shared shared = {Sys_MutexCreate(), 0};
    Test_Check(shared.mutex != NULL, "mutex created");
    Sys_Thread *adders[THREADS];
    for (int i = 0; i < THREADS; ++i)
        adders[i] = Sys_ThreadStart("adder", add_locked, &shared);
    for (int i = 0; i < THREADS; ++i)
        (void)Sys_ThreadJoin(adders[i]);
    Test_Check(shared.counter == (long)THREADS * INCREMENTS, "mutex serializes every increment");
    Sys_MutexDestroy(shared.mutex);

    Handoff handoff = {Sys_MutexCreate(), Sys_CondCreate(), 0};
    Test_Check(handoff.mutex && handoff.cond, "condition created");
    thread = Sys_ThreadStart("handoff", answer_handoff, &handoff);
    Sys_MutexLock(handoff.mutex);
    handoff.stage = 1;
    Sys_CondSignal(handoff.cond);
    while (handoff.stage != 2)
        Sys_CondWait(handoff.cond, handoff.mutex);
    Test_Check(!Sys_CondWaitFor(handoff.cond, handoff.mutex, 1), "an unsignalled timed wait times out");
    Sys_MutexUnlock(handoff.mutex);
    (void)Sys_ThreadJoin(thread);
    Sys_CondDestroy(handoff.cond);
    Sys_MutexDestroy(handoff.mutex);

    Sys_Fence fence;
    Test_Check(Sys_FenceInit(&fence, 5), "fence starts");
    Test_Check(Sys_FenceValue(&fence) == 5 && Sys_FenceReached(&fence, 5) && !Sys_FenceReached(&fence, 6),
               "fence starts at its value");
    Sys_FenceSignal(&fence, 3);
    Test_Check(Sys_FenceValue(&fence) == 5, "a fence never goes back");
    Test_Check(!Sys_FenceWaitFor(&fence, 6, 1), "a timed wait for a value not reached times out");
    Sys_FenceSignal(&fence, 0);
    Sys_FenceClose(&fence);

    Test_Check(Sys_FenceInit(&fence, 0), "fence restarts");
    thread = Sys_ThreadStart("fence", signal_fence, &fence);
    Sys_FenceWait(&fence, 100);
    Test_Check(Sys_FenceValue(&fence) == 100, "wait returns once another thread signals the value");
    Test_Check(Sys_FenceWaitFor(&fence, 50, 0), "a reached value needs no wait");
    (void)Sys_ThreadJoin(thread);
    Sys_FenceClose(&fence);
    Test_Check(Sys_ThreadCurrent() != 0, "the calling thread has an identifier");

    Test_Check(!Sys_FenceInit(NULL, 0), "no fence is refused");
    Sys_FenceClose(NULL);
    /* A timed wait lasts at least one period of the rate. */
    static const uint32_t rates[] = {984, 37};
    Test_Check(Sys_FenceInit(&fence, 0), "the paced fence starts");
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i) {
        const uint32_t period_ms = 1000u / rates[i];
        const uint64_t start = Sys_ThreadClock();
        Test_Check(!Sys_FenceWaitFor(&fence, 1, period_ms), "an unsignalled period times out");
        Test_Check(Sys_ThreadClock() - start >= (uint64_t)(period_ms - 1u) * 1000000u, "the period passed");
    }
    Sys_FenceSignal(&fence, UINT64_MAX);
    Test_Check(Sys_FenceWaitFor(&fence, UINT64_MAX, UINT32_MAX), "the last value is reached");
    Sys_FenceClose(&fence);
    return 0;
}
