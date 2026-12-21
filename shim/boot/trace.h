/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef NATIVE_DECOMP_TRACE_H
#define NATIVE_DECOMP_TRACE_H
#include <stdint.h>
#include "../../code/debug/native_hook.h"
/* Boot hit census. The oracle's boot-to-menu trace (boot-trace.tsv, in first-hit order) is compiled
 * into native_trace_entries by trace_table.h. With RAGE_DECOMP_TRACE the original units are built with
 * -finstrument-functions and the first entry of each trace function prints
 *     boot-step: <n>/<total> <function>
 * so the supervisor's console follows the boot and n is measured, not inferred from a stop. */
typedef struct {
    unsigned order;       /* position in the oracle's first-hit order, 1-based */
    unsigned address;     /* us-rev1 virtual address the oracle saw */
    int shim_bound;       /* bound to a clean shim: no original body to instrument */
    const char *names[5]; /* symbols that may name the function in this source pin, 0-terminated */
} NativeTraceEntry;
extern const NativeTraceEntry native_trace_entries[];
extern const unsigned native_trace_count;
/* Effective link bindings grouped by native entry point. The hook logs the first
 * actual entry, independently of the original-code census. */
typedef struct {
    const char *native;
    const char *bound;
} NativeShimEntry;
extern const NativeShimEntry native_shim_entries[];
extern const unsigned native_shim_count;
/* The game's other original functions (symbol_addrs.txt, neither in the trace nor bound to a native): with N64C_CALLS
 * their calls are recorded and named as the trace's are. */
extern const char *const native_trace_functions[];
extern const unsigned native_trace_function_count;
/* Resolve the entries and arm the hook. Call before the original entry runs. */
#ifdef _WIN32
#define native_trace_init NATIVE_ABSENT(void (*)(void)) /* native_hook.h: the Windows build has no census */
#else
void native_trace_init(void) __attribute__((weak));
#endif
/* First occurrence of a runtime milestone (thread start, PI DMA, gfx task, audio task): native_trace_event, in native_hook.h. */
/* Where the census stands; prints once (the stop that ends the run calls it): native_trace_summary, in native_hook.h. */

/* Call frames for the run-on diagnostics (runon.c). The entry hook also keeps, per thread, the instrumented frames
 * that are live: the function, its frame pointer (the units are built with -fno-omit-frame-pointer), its return
 * address, and the callee-saved registers as its caller had them where the function had not saved them yet. */
enum { NATIVE_TRACE_DEPTH = 512 };
typedef struct {
    void *fn, *frame, *site;
    unsigned long regs[3]; /* ebx, esi, edi at the entry hook (i386); 0 elsewhere */
} NativeTraceFrame;
typedef struct NativeTraceStack {
    unsigned long thread;   /* pthread_t of the owner */
    unsigned depth;         /* may exceed NATIVE_TRACE_DEPTH: deeper frames are counted, not kept */
    struct NativeTraceStack *next;
    NativeTraceFrame frame[NATIVE_TRACE_DEPTH];
} NativeTraceStack;
/* The calling thread's stack (NULL before its first instrumented call). */
NativeTraceStack *native_trace_stack(void);
/* The stack of the thread that entered an instrumented function last (the baton holder), and all stacks. */
NativeTraceStack *native_trace_last_stack(void);
NativeTraceStack *native_trace_stacks(void);
/* The function symbol containing address (offset into it), or NULL. */
const char *native_trace_symbol(const void *address, unsigned *offset);
/* Census position: first hits so far, the trace size, and the last function hit (NULL before the first). */
unsigned native_trace_position(unsigned *total, const char **last);
/* Run-on diagnostics (runon.c, built with the census): init arms them when NATIVE_RUN_ON=1 (returns 1 then); end prints
 * the run's failure list and returns the exit code (78 when anything failed, else rc). */
#ifdef _WIN32
#define native_runon_requested NATIVE_ABSENT(int (*)(void))
#define native_runon_init NATIVE_ABSENT(int (*)(void))
#define native_runon_end NATIVE_ABSENT(int (*)(int))
#else
/* 1 when the run asked for the run-on boot (NATIVE_RUN_ON=1): the crash handler is then left to runon.c. */
int native_runon_requested(void) __attribute__((weak));
int native_runon_init(void) __attribute__((weak));
int native_runon_end(int rc) __attribute__((weak));
#endif
/* The reach stream (boot/reach.h): once per poll native_trace_reach_tick (native_hook.h) sends the run's newly entered functions
 * on the datagram socket NATIVE_INPUT + ".reach", for the rows named by the file N64C_REACH_ROWS. */
#endif
