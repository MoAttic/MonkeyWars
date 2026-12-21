/* SPDX-License-Identifier: GPL-3.0-or-later */
/* n64compat_glue: the host frame driver and RSP task dispatch. This is the only place that ties the
 * adapters together (sched, vi, pi, cont, gfx); every function is a ledger-tracked adapter, no framework. */
#include "../../code/debug/dbg_prof.h"
#include "n64c_internal.h"
#include "../../code/debug/dbg_diag.h"
#include "n64c_memory.h"
#include "boot_system.h"
#include "n64c_host_fpu.h"
#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct { N64cTaskFn fn; void *user; } handlers[3];
static R_PresentFn present_fn;
static void *present_user;
static u64 *rendered_output; /* output buffer of the last graphics task the native RSP ran */


void n64c_set_task_handler(u32 type, N64cTaskFn fn, void *user)
{
    if (type < 3) {
        handlers[type].fn = fn;
        handlers[type].user = user;
    }
}
void n64c_set_present(R_PresentFn fn, void *user)
{
    present_fn = fn;
    present_user = user;
}
void osSpTaskLoad(OSTask *t) { (void)t; }
/* A task the game starts while it runs is handled after its round, on the host's own stack: the handlers draw and play, and
 * the game's stack is a small one. */
enum { MAX_PENDING_TASKS = 8 };
static struct { OSTask *task; N64cTaskFn fn; void *user; } pending[MAX_PENDING_TASKS];
static unsigned pending_count;
static void drain_tasks(void)
{
    for (unsigned i = 0; i < pending_count; i++) {
        N64C_HOST_FPU_SCOPE();
        pending[i].fn(pending[i].task, pending[i].user);
    }
    pending_count = 0;
}
/* The RSP work runs inside the call, where guest time stands still; the game sees the SP (and DP, for graphics)
 * events after the oracle's exact virtual task durations (ultramodern/reference: 8 ms graphics, 2 ms other RSP)
 * so 1:1 lockstep observes identical SP/DP interrupt timestamps. The audio task is handed to the audio adapter,
 * which owns the PCM sink. */
enum {
    GFX_TASK_MS = 8,
    RSP_TASK_MS = 2,
    GFX_TASK_TICKS = OS_CPU_COUNTER * GFX_TASK_MS / 1000,
    RSP_TASK_TICKS = OS_CPU_COUNTER * RSP_TASK_MS / 1000
};
static void rsp_task_done(void *graphics)
{
    (void)graphics;
    n64c_event_post(OS_EVENT_SP); /* the RSP and the RDP finish together: one event ends the task */
}
void osSpTaskStartGo(OSTask *t)
{
#if __SIZEOF_POINTER__ > 4
    const int guest = t && !n64c_record_is_host(t); /* the layout the task was tagged with (n64c_host_record) */
    const u32 type = guest ? ((const N64cGuestTask *)t)->type : t->type;
    u64 *out_buf = guest ? (u64 *)guest_pointer(((const N64cGuestTask *)t)->output_buff) : t->output_buff;
#else
    const u32 type = t->type;
    u64 *out_buf = t->output_buff;
#endif
    if (type < 3 && handlers[type].fn) {
        if (n64c_sched_on_guest()) {
            if (pending_count == MAX_PENDING_TASKS) n64c_memory_stop("rsp-task-queue-full");
            pending[pending_count].task = t;
            pending[pending_count].fn = handlers[type].fn;
            pending[pending_count].user = handlers[type].user;
            pending_count++;
        } else {
            N64C_HOST_FPU_SCOPE();
            handlers[type].fn(t, handlers[type].user);
        }
    }
    if (type == M_GFXTASK) rendered_output = out_buf;
    n64c_clock_schedule(n64c_clock_now() + (type == M_GFXTASK ? GFX_TASK_TICKS : RSP_TASK_TICKS), rsp_task_done,
                        type == M_GFXTASK ? (void *)t : NULL);
}
s32 osDpSetNextBuffer(void *buffer, u64 size)
{
    if (buffer && buffer == (void *)rendered_output) return 0;
    if (Dbg_DiagStop && Dbg_DiagStop("rdp-buffer", 1)) { /* run-on: the buffer is dropped, the DP completes */
        n64c_event_post(OS_EVENT_DP);
        return 0;
    }
    fprintf(stderr, "boot-missing: rdp-buffer %p size 0x%llx (no native RDP command interpreter)\n", buffer,
            (unsigned long long)size);
    fflush(stderr);
    _Exit(78);
}
void n64c_init(const IN_Config *cfg)
{
    n64c_sched_reset();
    pending_count = 0;
    Sys_OsSetDrain(drain_tasks);
    Boot_SystemReset();
    n64c_memory_close();
    Boot_DisplayReset();
    Pack_Close();
    IN_ContReset(cfg);
    memset(handlers, 0, sizeof handlers);
    present_fn = NULL;
    rendered_output = NULL;
    if (cfg && cfg->rom_path)
        Pack_Open(cfg->rom_path);
}
void n64c_shutdown(void)
{
    n64c_sched_reset();
    pending_count = 0;
    Boot_SystemReset();
    n64c_memory_close();
    Pack_Close();
    in_cont_close();
}
void n64c_run_idle(void) { n64c_sched_run_idle(); }
uint32_t n64c_waiting_threads(void) { return n64c_sched_waiting(); }
int n64c_thread_count(void) { return n64c_sched_alive(); }
/* A held retrace: the window shows the VI's current image again (the options screen draws over it) while no guest
 * thread runs and the clock stays put, so no poll, VI or interrupt happens until the hold ends. */
int n64c_frame_held(void)
{
    if (present_fn) {
        N64C_HOST_FPU_SCOPE();
        present_fn(Boot_DisplayShown(), present_user);
    }
    return n64c_sched_alive();
}
int n64c_frame(void)
{
    NATIVE_ZONE(zr1,"game-run");
    n64c_sched_run_idle();
    NATIVE_ZONE_END(zr1);
    NATIVE_ZONE(zvi,"vi-retrace");
    n64c_clock_advance_to(Boot_DisplayNextRetrace()); /* the retrace is a device event on the clock */
    NATIVE_ZONE_END(zvi);
    NATIVE_ZONE(zr2,"game-run");
    n64c_sched_run_idle();
    NATIVE_ZONE_END(zr2);
    if (present_fn) {
        N64C_HOST_FPU_SCOPE();
        present_fn(Boot_DisplayShown(), present_user);
    }
    return n64c_sched_alive();
}
