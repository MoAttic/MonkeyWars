/* SPDX-License-Identifier: GPL-3.0-or-later */
/* n64compat_glue: the host frame driver and RSP task dispatch. This is the only place that ties the
 * adapters together (sched, vi, pi, cont, gfx); every function is a ledger-tracked adapter, no framework. */
#include "../debug/n64c_prof.h"
#include "n64c_internal.h"
#include "../debug/n64c_diag.h"
#include "../audio/n64c_audio.h"
#include "n64c_memory.h"
#include "n64c_system.h"
#include "n64c_host_fpu.h"
#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct { N64cTaskFn fn; void *user; } handlers[3];
static N64cPresentFn present_fn;
static void *present_user;
static u64 *rendered_output; /* output buffer of the last graphics task the native RSP ran */


void n64c_set_task_handler(u32 type, N64cTaskFn fn, void *user)
{
    if (type < 3) {
        handlers[type].fn = fn;
        handlers[type].user = user;
    }
}
void n64c_set_present(N64cPresentFn fn, void *user)
{
    present_fn = fn;
    present_user = user;
}
void osSpTaskLoad(OSTask *t) { (void)t; }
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
    n64c_event_post(OS_EVENT_SP);
    if (graphics) n64c_event_post(OS_EVENT_DP);
}
void osSpTaskStartGo(OSTask *t)
{
#if __SIZEOF_POINTER__ > 4
    const int guest = t && !n64c_record_is_host(t); /* the layout the task was tagged with (n64c_host_record) */
    const u32 type = guest ? ((const N64cGuestTask *)t)->type : t->type;
    u64 *out_buf = guest ? (u64 *)n64c_guest_pointer(((const N64cGuestTask *)t)->output_buff) : t->output_buff;
#else
    const u32 type = t->type;
    u64 *out_buf = t->output_buff;
#endif
    if (type < 3 && handlers[type].fn) {
        N64C_HOST_FPU_SCOPE();
        handlers[type].fn(t, handlers[type].user);
    }
    if (type == M_GFXTASK) rendered_output = out_buf;
    n64c_clock_schedule(n64c_clock_now() + (type == M_GFXTASK ? GFX_TASK_TICKS : RSP_TASK_TICKS), rsp_task_done,
                        type == M_GFXTASK ? (void *)t : NULL);
}
s32 osSpTaskYielded(OSTask *t) { (void)t; return 0; }
s32 osDpSetNextBuffer(void *buffer, u64 size)
{
    if (buffer && buffer == (void *)rendered_output) return 0;
    if (n64c_diag_stop && n64c_diag_stop("rdp-buffer", 1)) { /* run-on: the buffer is dropped, the DP completes */
        n64c_event_post(OS_EVENT_DP);
        return 0;
    }
    fprintf(stderr, "boot-missing: rdp-buffer %p size 0x%llx (no native RDP command interpreter)\n", buffer,
            (unsigned long long)size);
    fflush(stderr);
    _Exit(78);
}
void n64c_init(const N64cConfig *cfg)
{
    n64c_sched_reset();
    n64c_system_reset();
    n64c_memory_close();
#ifndef RAGE_NO_SDK_AUDIO
    n64c_audio_reset();
#endif
    n64c_vi_reset();
    n64c_pi_close();
    n64c_cont_reset(cfg);
    memset(handlers, 0, sizeof handlers);
    present_fn = NULL;
    rendered_output = NULL;
    if (cfg && cfg->rom_path)
        n64c_pi_open(cfg->rom_path);
}
void n64c_shutdown(void)
{
    n64c_sched_reset();
    n64c_system_reset();
    n64c_memory_close();
#ifndef RAGE_NO_SDK_AUDIO
    n64c_audio_reset();
#endif
    n64c_pi_close();
    n64c_cont_close();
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
        present_fn(n64c_vi_current_fb(), present_user);
    }
    return n64c_sched_alive();
}
int n64c_frame(void)
{
    N64C_ZONE(zr1,"game-run");
    n64c_sched_run_idle();
    N64C_ZONE_END(zr1);
    N64C_ZONE(zvi,"vi-retrace");
    n64c_clock_advance_to(n64c_vi_next_retrace_time()); /* the retrace is a device event on the clock */
    N64C_ZONE_END(zvi);
    N64C_ZONE(zr2,"game-run");
    n64c_sched_run_idle();
    N64C_ZONE_END(zr2);
    if (present_fn) {
        N64C_HOST_FPU_SCOPE();
        present_fn(n64c_vi_current_fb(), present_user);
    }
    return n64c_sched_alive();
}
