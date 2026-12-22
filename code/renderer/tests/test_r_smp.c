/* SPDX-License-Identifier: GPL-3.0-or-later */
/* r_smp on a fake platform: r_smp 0 hands the table back untouched; r_smp 1 draws every list on the render thread, in
 * order and intact after the caller reused its list, and every other call waits until the draws before it are done.
 * Entries the platform lacks stay NULL, and shutdown stops the thread after the last draw. */
#undef NDEBUG /* the checks are the test: an NDEBUG build must still run them */
#include "renderer/r_smp.h"
#include "sys/sys_thread.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

enum { FRAMES = 500 };

static uint64_t frame_thread;
static _Atomic int drawn;
static _Atomic int off_thread;
static _Atomic int wrong;
static int presented_after[FRAMES + 1];
static int presents;
static bool shut;

static bool fake_init(const Sys_Config *config) { (void)config; return true; }
static void fake_shutdown(void) { shut = true; }
static bool fake_render(const R_CommandList *commands)
{
    const int n = atomic_load(&drawn) + 1;
    if (Sys_ThreadCurrent() != frame_thread) atomic_fetch_add(&off_thread, 1);
    if (commands->pass_count != 1 || commands->passes[0].clear_depth != (float)n) atomic_fetch_add(&wrong, 1);
    atomic_store(&drawn, n);
    return n != 7; /* the platform refuses the seventh draw */
}
static bool fake_present(void)
{
    if (presents <= FRAMES) presented_after[presents++] = atomic_load(&drawn);
    return true;
}

int main(void)
{
    frame_thread = Sys_ThreadCurrent();
    const R_HostSys fake = {.init = fake_init, .shutdown = fake_shutdown, .present = fake_present, .render = fake_render};
    assert(R_SmpSys(&fake, false) == &fake);
    assert(R_SmpSys(NULL, true) == NULL);

    const R_HostSys *sys = R_SmpSys(&fake, true);
    assert(sys && sys != &fake);
    assert(sys->init && sys->render && sys->present && !sys->poll_input && !sys->window);
    assert(sys->init(NULL));
    R_Pass pass;
    memset(&pass, 0, sizeof pass);
    const R_CommandList list = {.passes = &pass, .pass_count = 1, .pass_capacity = 1};
    int refused_seen = 0;
    for (int i = 1; i <= FRAMES; ++i) {
        pass.clear_depth = (float)i;
        if (!sys->render(&list)) refused_seen++;
        pass.clear_depth = -1.0f; /* the caller reuses its list at once */
        assert(sys->present());
        assert(presented_after[i - 1] == i); /* present waited for the draw before it */
    }
    sys->shutdown();
    assert(shut);
    assert(atomic_load(&drawn) == FRAMES);    assert(atomic_load(&wrong) == 0);
    assert(atomic_load(&off_thread) == FRAMES);
    assert(refused_seen == 1);
    const R_SmpStats stats = R_SmpGetStats();
    assert(stats.drawn == FRAMES && stats.failed == 1);
    puts("r_smp: ok");
    return 0;
}
