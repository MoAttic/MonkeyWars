/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The debug flavour's start: reads the diagnostic switches and installs the probes. Linked only when RAGE_DEBUG_SWITCHES is
 * on (shim/cmake/n64compat.cmake); native_debug_boot_off.c stands in for it otherwise. */
#include "native_debug.h"
#include "native_debug_switches.h"
#include "native_probe.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>

/* One line per change of the local player's ammo count, so a headless case reads the shots a press spent from the log. */
static void log_ammo(int slot, int count)
{
    fprintf(stderr, "match: local ammo slot %d count %d\n", slot, count);
}

/* A movie replays on any machine and speed, so the counter shows one rate. */
static int fixed_rate(void)
{
    return 60;
}

/* NATIVE_TLB_TRACE: one line per mapped and unmapped TLB entry. */
static void log_tlb(int map, int index, unsigned page_mask, const void *vaddr, unsigned even, unsigned odd)
{
    if (map)
        fprintf(stderr, "n64c-tlb: map %d pm %#x v %p even %#x odd %#x\n", index, page_mask, vaddr, even, odd);
    else
        fprintf(stderr, "n64c-tlb: unmap %d\n", index);
}

/* NATIVE_PI_CUTS: one line per DMA that cuts a typed field (the wave-5 cut table). */
static void log_pi_cut(const char *field, unsigned rom, unsigned width, unsigned from, unsigned to, unsigned dma, unsigned host)
{
    fprintf(stderr, "pi-cut: field=%s rom=0x%08x width=%u delivered=%u-%u dma=0x%08x ram=0x%08x\n", field, rom, width, from, to,
            dma, host);
}

/* Each blob a DMA reached that nothing types, named once. The most a run names is the table's size, then each is named again. */
enum { SEEN_MAX = 256 };

/* NATIVE_LAYOUT_GATE=log: a diagnostic run that lists every untyped blob and serves it raw. */
static int serve_untyped_raw(const char *blob, unsigned rom)
{
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static unsigned seen[SEEN_MAX], count;
    int first = 1;
    pthread_mutex_lock(&lock);
    for (unsigned i = 0; i < count; i++)
        if (seen[i] == rom) first = 0;
    if (first && count < SEEN_MAX) seen[count++] = rom;
    pthread_mutex_unlock(&lock);
    if (first) fprintf(stderr, "boot-diag: untyped blob %s ROM 0x%08x\n", blob, rom);
    return 1;
}

/* NATIVE_MISSING_SWEEP=1: the sweep boot. Each unlinked symbol is reported once as "boot-missing-sweep: SYMBOL" on its first call
 * and the call returns 0, so one run lists every stub the match reaches. */
static int sweep_missing(const char *symbol)
{
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static const char *seen[SEEN_MAX];
    static unsigned count;
    int first = 0;
    pthread_mutex_lock(&lock);
    unsigned i;
    for (i = 0; i < count; i++)
        if (!strcmp(seen[i], symbol)) break;
    if (i == count && count < SEEN_MAX) {
        seen[count++] = symbol;
        first = 1;
    }
    pthread_mutex_unlock(&lock);
    if (first) {
        fprintf(stderr, "boot-missing-sweep: %s\n", symbol);
        fflush(stderr);
    }
    return 1;
}

static int on(NativeDebugSwitch option)
{
    const char *text = n64c_debug_env(option);
    return text && *text && *text != '0';
}

void native_debug_boot(void)
{
    if (n64c_debug_env(NativeDebugAmmoLog)) native_ammo_probe = log_ammo;
    if (n64c_debug_env(NativeDebugTasPlay)) native_rate_source = fixed_rate;
    if (on(NativeDebugTlbTrace)) native_tlb_probe = log_tlb;
    if (n64c_debug_env(NativeDebugPiCuts)) native_pi_cut_probe = log_pi_cut;
    const char *gate = n64c_debug_env(NativeDebugLayoutGate);
    if (gate && !strcmp(gate, "log")) native_untyped_probe = serve_untyped_raw;
    const char *sweep = n64c_debug_env(NativeDebugMissingSweep);
    if (sweep && !strcmp(sweep, "1")) native_missing_probe = sweep_missing;
}
