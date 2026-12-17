/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The guest's FCSR control word on an AArch64 FPCR (contracts and policy in n64c_fpcr.h). */
#include "n64c_fpcr.h"
#include <stddef.h>
#include <stdio.h>

#define FPCR_TRAPS (0x1Fu << 8)  /* IOE, DZE, OFE, UFE, IXE */
#define FPCR_RMODE (3u << 22)
#define FPCR_FZ (1u << 24)
#define FPCR_REFUSED ((1u << 15) | (1u << 19) | (1u << 25) | (1u << 26)) /* IDE, FZ16, DN, AHP: no FCSR meaning */
#define FCSR_RM 3u
#define FCSR_ENABLES (0x1Fu << 7)
#define FCSR_FS (1u << 24)

/* FCSR enable bit 7+i (inexact, underflow, overflow, divide by zero, invalid) is FPCR bit 12-i (IXE, UFE, OFE, DZE, IOE). */
static const char *const enable_names[5] = {"inexact", "underflow", "overflow", "divide-by-zero", "invalid"};
/* FCSR RM (nearest, zero, plus infinity, minus infinity) to FPCR RMode (nearest, plus infinity, minus infinity, zero). */
static const u32 to_rmode[4] = {0, 3, 1, 2};
static const u32 from_rmode[4] = {0, 2, 3, 1};

#if defined(__aarch64__)
static u64 cpu_read(void)
{
    u64 value;
    __asm__ volatile("mrs %0, fpcr" : "=r"(value));
    return value;
}
static void cpu_write(u64 value) { __asm__ volatile("msr fpcr, %0" : : "r"(value)); }
static const N64cFpcrPort cpu = {cpu_read, cpu_write};
#define DEFAULT_PORT (&cpu)
#else
#define DEFAULT_PORT NULL /* no FPCR on this host: only a port a test installs */
#endif
static const N64cFpcrPort *port = DEFAULT_PORT;
/* The enables the guest wrote on this thread that the core did not keep. FPCR is per thread, and so is this. */
static _Thread_local u32 dropped;

void n64c_fpcr_port_set(const N64cFpcrPort *replacement) { port = replacement ? replacement : DEFAULT_PORT; }

static u64 fpcr_traps(u32 fcsr)
{
    u64 traps = 0;
    for (unsigned i = 0; i < 5; i++)
        if (fcsr & (1u << (7 + i))) traps |= 1ull << (12 - i);
    return traps;
}
static u32 fcsr_enables(u64 fpcr)
{
    u32 enables = 0;
    for (unsigned i = 0; i < 5; i++)
        if (fpcr & (1ull << (12 - i))) enables |= 1u << (7 + i);
    return enables;
}

/* Each enable a core drops is named once per process, the first time a guest asks for it. */
static void name_dropped(u32 enables)
{
    static u32 named;
    const u32 fresh = enables & ~__atomic_fetch_or(&named, enables, __ATOMIC_RELAXED);
    if (!fresh) return;
    char list[64];
    size_t at = 0;
    list[0] = 0;
    for (unsigned i = 0; i < 5; i++)
        if (fresh & (1u << (7 + i)))
            at += (size_t)snprintf(list + at, sizeof list - at, "%s%s", at ? " " : "", enable_names[i]);
    fprintf(stderr, "boot-fpu: this core keeps no FPCR trap enable for %s (FCSR 0x%08x); the guest FCSR keeps the bits "
            "and no trap is raised\n", list, (unsigned)fresh);
}

const char *n64c_fpcr_get_control(u32 *control)
{
    if (!port) return "FPU-platform";
    const u64 fpcr = port->read();
    if (fpcr & FPCR_REFUSED) return "FPU-control";
    *control = from_rmode[(fpcr & FPCR_RMODE) >> 22] | fcsr_enables(fpcr) | dropped | ((fpcr & FPCR_FZ) ? FCSR_FS : 0);
    return NULL;
}

const char *n64c_fpcr_set_control(u32 control, u32 *previous)
{
    const char *failed = n64c_fpcr_get_control(previous);
    if (failed) return failed;
    if (control & ~(FCSR_RM | FCSR_ENABLES | FCSR_FS)) return "FPU-unsupported-bits";
    const u64 want = (port->read() & ~(u64)(FPCR_TRAPS | FPCR_RMODE | FPCR_FZ)) | (u64)to_rmode[control & FCSR_RM] << 22 |
                     fpcr_traps(control) | ((control & FCSR_FS) ? FPCR_FZ : 0);
    port->write(want);
    const u64 got = port->read();
    /* Rounding and flush are architectural: they read back exactly. An enable may only be dropped, never added. */
    if ((got ^ want) & ~(u64)FPCR_TRAPS || (got & ~want & FPCR_TRAPS)) return "FPU-control";
    dropped = control & FCSR_ENABLES & ~fcsr_enables(got);
    name_dropped(dropped);
    return NULL;
}

u32 n64c_fpcr_traps_mask(void)
{
    const u64 fpcr = port->read();
    if (fpcr & FPCR_TRAPS) port->write(fpcr & ~(u64)FPCR_TRAPS);
    return (u32)fpcr;
}

void n64c_fpcr_traps_restore(u32 saved)
{
    if (saved & FPCR_TRAPS) port->write((port->read() & ~(u64)FPCR_TRAPS) | (saved & FPCR_TRAPS));
}
