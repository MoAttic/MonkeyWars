/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_SMP_H
#define R_SMP_H
#include "r_host.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* r_smp: the render thread of the native host. With r_smp 1 the host's platform table is wrapped so its render call
 * (Sys_Draw) no longer records the GPU work on the frame thread: the command list is captured as an immutable frame
 * packet (renderer/r_framequeue.h) and a render thread records and submits it, while the frame thread goes back to
 * the game. Every other platform call (present, resources, input, display, capture) first waits until the render
 * thread drew every packet, so the platform is only ever touched by one thread at a time, and the swapchain is still
 * acquired and presented on the window's thread. The queue is FIFO and two deep: every picture is drawn, in order, and
 * the frame thread runs at most one picture ahead.
 *
 * With r_smp 0 the table is handed back as it came, and nothing about the frame changes. */

/* The table the host opens with: sys itself when smp is false, else the wrapped table. A wrapped table whose render
 * thread cannot start is sys itself too. One host at a time: the wrapper's shutdown stops its thread. */
const R_HostSys *R_SmpSys(const R_HostSys *sys, bool smp);

/* Waits until the render thread drew every published packet, so a caller that changes the device or the thread layout
 * finds no GPU work in flight. A no-op without a render thread. */
void R_SmpDrain(void);

typedef struct {
    uint64_t drawn;  /* packets the render thread drew */
    uint64_t drains; /* platform calls that waited for the render thread */
    uint64_t failed; /* draws the platform refused, each reported by the next render or present call */
} R_SmpStats;

R_SmpStats R_SmpGetStats(void);

#ifdef __cplusplus
}
#endif
#endif
