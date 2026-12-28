/* SPDX-License-Identifier: GPL-3.0-or-later */
/* r_smp on a fake platform, run with 0 and again with 1 over every rate and size of the test matrix. With 0 the table is
 * handed back untouched and every list draws on the calling thread. With 1 every list draws on the render thread, in order
 * and intact after the caller reused its list, and every other call waits until the draws before it are done. Entries the
 * platform lacks stay NULL, and shutdown stops the thread after the last draw. */
#include "renderer/r_smp.h"
#include "sys/sys_thread.h"
#include "test_check.h"
#include "test_matrix.h"
#include <stdatomic.h>
#include <string.h>

enum { TICK_HZ = 30, REFUSED_FRAME = 7 };

static uint64_t frame_thread;
static _Atomic int drawn;
static _Atomic int off_thread;
static _Atomic int wrong;
static int submitted;
static int refused_seen;
static uint32_t target_width, target_height;
static bool shut;

static bool fake_init(const Sys_Config *config) {
    (void)config;
    return true;
}
static void fake_shutdown(void) { shut = true; }
static bool fake_render(const R_CommandList *commands) {
    const int n = atomic_load(&drawn) + 1;
    if (Sys_ThreadCurrent() != frame_thread)
        atomic_fetch_add(&off_thread, 1);
    if (commands->pass_count != 1 || commands->passes[0].clear_depth != (float)n)
        atomic_fetch_add(&wrong, 1);
    atomic_store(&drawn, n);
    return n != REFUSED_FRAME; /* the platform refuses one draw */
}
static bool fake_present(void) { return true; }
static bool fake_set_render_size(uint32_t width, uint32_t height) {
    if (atomic_load(&drawn) != submitted)
        atomic_fetch_add(&wrong, 1); /* a draw was still in flight */
    target_width = width;
    target_height = height;
    return true;
}
static bool fake_render_target_size(uint32_t *width, uint32_t *height) {
    *width = target_width;
    *height = target_height;
    return true;
}

/** The table under test, as the matrix callback takes it. */
typedef struct {
    const R_HostSys *sys;
} Table;

/**
 * Draws the renders of one game tick at a display rate into a target of one size, then presents.
 *
 * @param rate Display rate.
 * @param size Render target size.
 * @param user The Table under test.
 * @return Zero; a failed check ends the run.
 */
static int draw_tick(const TestMatrixRate *rate, const TestMatrixSize *size, void *user) {
    const R_HostSys *sys = ((const Table *)user)->sys;
    uint32_t width = 0, height = 0;
    Test_Check(sys->set_render_size(size->width, size->height), "the size is set");
    Test_Check(sys->render_target_size(&width, &height) && width == size->width && height == size->height,
               "the size reads back");
    R_Pass pass;
    memset(&pass, 0, sizeof pass);
    const R_CommandList list = {.passes = &pass, .pass_count = 1, .pass_capacity = 1};
    const unsigned renders = (rate->hz + TICK_HZ - 1) / TICK_HZ;
    for (unsigned i = 0; i < renders; ++i) {
        pass.clear_depth = (float)++submitted;
        if (!sys->render(&list))
            ++refused_seen;
        pass.clear_depth = -1.0f; /* the caller reuses its list at once */
    }
    if (!sys->present())
        ++refused_seen;
    Test_Check(atomic_load(&drawn) == submitted, "present waited for every draw before it");
    return 0;
}

/**
 * Opens the table at one r_smp setting, sweeps the matrix through it and shuts it down.
 *
 * @param smp r_smp.
 */
static void run(bool smp) {
    atomic_store(&drawn, 0);
    atomic_store(&off_thread, 0);
    atomic_store(&wrong, 0);
    submitted = 0;
    refused_seen = 0;
    shut = false;
    const R_HostSys fake = {.init = fake_init,
                            .shutdown = fake_shutdown,
                            .present = fake_present,
                            .render = fake_render,
                            .render_target_size = fake_render_target_size,
                            .set_render_size = fake_set_render_size};
    const R_HostSys *sys = R_SmpSys(&fake, smp);
    Test_Check(sys != nullptr && (sys == &fake) == !smp, "r_smp 0 keeps the table and r_smp 1 wraps it");
    Test_Check(sys->init && sys->render && sys->present && !sys->poll_input && !sys->window,
               "entries the platform lacks stay empty");
    Test_Check(sys->init(nullptr), "the platform starts");
    Test_Check(TestMatrix_EachPair(draw_tick, &(Table){sys}) == 0, "every rate and size draws");
    sys->shutdown();
    R_SmpDrain(); /* nothing is left to wait for */
    Test_Check(shut, "the platform shut down");
    Test_Check(atomic_load(&drawn) == submitted && atomic_load(&wrong) == 0, "every list drew intact and in order");
    Test_Check(atomic_load(&off_thread) == (smp ? submitted : 0), "the lists drew on the thread r_smp names");
    Test_Check(refused_seen == 1, "the refused draw is reported once");
    const R_SmpStats stats = R_SmpGetStats();
    Test_Check(stats.drawn == (smp ? (uint64_t)submitted : 0U) && stats.failed == (smp ? 1U : 0U),
               "only the render thread counts");
}

int main(void) {
    frame_thread = Sys_ThreadCurrent();
    Test_Check(R_SmpSys(nullptr, false) == nullptr && R_SmpSys(nullptr, true) == nullptr, "no table stays none");
    run(false); /* first, so the render thread counters are still zero */
    run(true);
    puts("r_smp: ok at 0 and 1");
    return 0;
}
