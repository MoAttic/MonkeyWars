/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native tasks (n64c_native_task_create): a task that waits on a queue and handles each message with a plain function
 * runs in the scheduler exactly as the guest thread loop it replaces. The same program is run with a guest thread worker and
 * with a native task. The scheduler trace and the order of events must be equal. Then the order rules are checked on
 * their own: a task of lower priority runs only when the threads above it block, a reply that wakes a higher thread takes
 * over before the next message, a jam goes to the front, and raising the priority of a task preempts at once. */
#include "../core/n64c_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "native_task:%d: %s\n", __LINE__, #x); exit(1); } } while (0)

static char events[256];
static char trace_lines[2048];
static void note(const char *what, u32 v)
{
    char t[16];
    snprintf(t, sizeof t, "%s%u ", what, v);
    strncat(events, t, sizeof events - strlen(events) - 1);
}
static void on_trace(const char *line, void *user)
{
    (void)user;
    strncat(trace_lines, line, sizeof trace_lines - strlen(trace_lines) - 1);
    strncat(trace_lines, ",", sizeof trace_lines - strlen(trace_lines) - 1);
}

static OSMesgQueue work, reply;
static OSMesg work_slots[8], reply_slots[8];
static OSThread worker, producer, consumer;
static int __attribute__((unused)) use_native;

/* the worker's one step: note the message and send it on to the reply queue. It never blocks. */
static void step(void *message, unsigned word, void *arg)
{
    (void)message;
    (void)arg;
    note("w", word);
    osSendMesg(&reply, (OSMesg){.data32 = word}, OS_MESG_NOBLOCK);
}
static void worker_thread(void *arg)
{
    OSMesg m;
    for (;;) {
        osRecvMesg(&work, &m, OS_MESG_BLOCK);
        step(m.ptr, m.data32, arg);
    }
}
static void consumer_thread(void *arg)
{
    OSMesg m;
    (void)arg;
    for (;;) {
        osRecvMesg(&reply, &m, OS_MESG_BLOCK);
        note("c", m.data32);
    }
}
static void producer_thread(void *arg)
{
    (void)arg;
    for (u32 i = 1; i <= 3; i++) {
        osSendMesg(&work, (OSMesg){.data32 = i}, OS_MESG_NOBLOCK);
        note("p", i);
    }
    osJamMesg(&work, (OSMesg){.data32 = 9}, OS_MESG_NOBLOCK); /* the front of the queue */
    note("pj", 9);
    osSetThreadPri(&worker, 14);                              /* above the producer: the worker takes over here */
    note("pr", 14);
    osSendMesg(&work, (OSMesg){.data32 = 4}, OS_MESG_NOBLOCK);
    note("p", 4);
}
/* One run of the program. The worker has priority 11, the producer 13 and the consumer 15. */
static void program(int native, char *out_events, char *out_trace)
{
    N64cConfig cfg = {0};
    n64c_init(&cfg);
    events[0] = trace_lines[0] = 0;
    n64c_sched_trace(on_trace, NULL);
    use_native = native;
    osCreateMesgQueue(&work, work_slots, 8);
    osCreateMesgQueue(&reply, reply_slots, 8);
    if (native) n64c_native_task_create(&worker, 3, 11, &work, step, NULL);
    else osCreateThread(&worker, 3, worker_thread, NULL, NULL, 11);
    osCreateThread(&producer, 4, producer_thread, NULL, NULL, 13);
    osCreateThread(&consumer, 5, consumer_thread, NULL, NULL, 15);
    osStartThread(&consumer);
    osStartThread(&worker);
    osStartThread(&producer);
    n64c_run_idle();
    n64c_sched_trace(NULL, NULL);
    strcpy(out_events, events);
    strcpy(out_trace, trace_lines);
    if (native) CHECK(n64c_native_task_steps() == 5 && n64c_native_task_skips() == 0);
    n64c_shutdown();
}

/* ---- the order rules, on a native task alone ---- */
static OSThread task, high, low;
static OSMesgQueue tq, hq;
static OSMesg tslots[8], hslots[8];
static void rule_step(void *message, unsigned word, void *arg)
{
    (void)message;
    (void)arg;
    note("t", word);
    if (word == 2) osSendMesg(&hq, (OSMesg){.data32 = word}, OS_MESG_NOBLOCK); /* wakes the thread above the task */
}
static void high_thread(void *arg)
{
    OSMesg m;
    (void)arg;
    for (;;) {
        osRecvMesg(&hq, &m, OS_MESG_BLOCK);
        note("h", m.data32);
    }
}
static void low_thread(void *arg)
{
    (void)arg;
    note("l", 0);
}
static void rules(void)
{
    N64cConfig cfg = {0};
    n64c_init(&cfg);
    events[0] = 0;
    osCreateMesgQueue(&tq, tslots, 8);
    osCreateMesgQueue(&hq, hslots, 8);
    n64c_native_task_create(&task, 7, 11, &tq, rule_step, NULL);
    osCreateThread(&high, 8, high_thread, NULL, NULL, 15);
    osCreateThread(&low, 9, low_thread, NULL, NULL, 13);
    /* messages wait in the queue before anything starts. A jam goes to the front. */
    osSendMesg(&tq, (OSMesg){.data32 = 1}, OS_MESG_NOBLOCK);
    osSendMesg(&tq, (OSMesg){.data32 = 2}, OS_MESG_NOBLOCK);
    osSendMesg(&tq, (OSMesg){.data32 = 3}, OS_MESG_NOBLOCK);
    osJamMesg(&tq, (OSMesg){.data32 = 0}, OS_MESG_NOBLOCK);
    osStartThread(&high);
    osStartThread(&task);
    osStartThread(&low);
    n64c_run_idle();
    /* the low thread (13) runs before the task (11). The task then takes 0, 1 and 2. Message 2 wakes the high thread (15),
     * which runs before 3. */
    CHECK(strcmp(events, "l0 t0 t1 t2 h2 t3 ") == 0);
    n64c_shutdown();
}
/* ---- a step that can be run again ---- */
static int async_seen_in_step, async_seen_after_step, misses_seen, restart_seen;
static void again_step(void *message, unsigned word, void *arg)
{
    (void)message;
    (void)arg;
    /* a step starts without the opt in. A request made now would wait, and the shim must say so. */
    CHECK(!n64c_native_task_async_active());
    CHECK(n64c_native_task_async(1) == 0);
    async_seen_in_step = n64c_native_task_async_active();
    n64c_native_task_miss();
    n64c_native_task_miss();
    misses_seen = (int)n64c_native_task_take_misses();
    CHECK(n64c_native_task_take_misses() == 0);
    CHECK(n64c_native_task_async(0) == 1);
    CHECK(!n64c_native_task_async_active());
    n64c_native_task_async(1);
    if (word == 1) n64c_native_task_restart();
}
static void run_again(void)
{
    N64cConfig cfg = {0};
    n64c_init(&cfg);
    osCreateMesgQueue(&tq, tslots, 8);
    n64c_native_task_create(&task, 7, 11, &tq, again_step, NULL);
    osCreateThread(&low, 9, low_thread, NULL, NULL, 13);
    osSendMesg(&tq, (OSMesg){.data32 = 1}, OS_MESG_NOBLOCK);
    osStartThread(&task);
    osStartThread(&low);
    n64c_run_idle();
    /* the task read the restart ask that the step made, and the ask and the opt in are cleared for the next message */
    restart_seen = n64c_native_task_take_restart();
    async_seen_after_step = n64c_native_task_async_active();
    CHECK(async_seen_after_step == 0);
    CHECK(async_seen_in_step == 1);
    CHECK(misses_seen == 2);
    CHECK(restart_seen == 1);
    CHECK(n64c_native_task_take_restart() == 0);
    /* outside a step nothing opts in */
    CHECK(!n64c_native_task_active());
    CHECK(n64c_native_task_async(1) == 0);
    CHECK(!n64c_native_task_async_active());
    n64c_shutdown();
}
int main(void)
{
    char ev_thread[256], ev_native[256], tr_thread[2048], tr_native[2048];
    program(0, ev_thread, tr_thread);
    program(1, ev_native, tr_native);
    /* same events: 1 2 3 are queued, 9 jumps ahead, the raise to 14 hands the worker the CPU, 4 comes after */
    CHECK(strcmp(ev_thread, ev_native) == 0);
    /* same scheduler trace, line for line */
    CHECK(strcmp(tr_thread, tr_native) == 0);
    CHECK(strstr(ev_native, "w9 ") != NULL && strstr(ev_native, "pr14 ") != NULL);
    rules();
    run_again();
    printf("native_task: ok\n");
    return 0;
}
