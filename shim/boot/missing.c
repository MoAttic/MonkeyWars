/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "../../code/debug/native_probe.h"
#include "stop.h"
#include "../../code/debug/native_diag.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
/* The stop that ended the run, for a debugger holding the process in n64c_boot_stopped. */
const char *volatile n64c_boot_stop_symbol;
void (*volatile n64c_boot_stop_hook)(const char *symbol);
/* The process ends here. A supervisor that keeps the last presented frame on screen breaks on
 * this function and holds the process after the stop has been reported. */
__attribute__((noinline, noreturn)) void n64c_boot_stopped(void)
{
    _Exit(78);
}
long long n64c_boot_missing(const char *symbol)
{
    if (native_missing_probe && native_missing_probe(symbol))
        return 0; /* the sweep boot (native_debug_boot.c): the call returns 0 so one run lists every stub the match reaches */
    if (native_diag_missing && native_diag_missing(symbol))
        return 0; /* run-on: recorded in boot order; the call returns 0 and the boot goes on */
    fprintf(stderr, "boot-missing: %s\n", symbol);
    fflush(stderr);
    if (native_trace_summary) native_trace_summary();
    /* A stub may be called on a shim worker. The run ends instead of returning an invented value
     * or stranding the scheduler's baton. */
    n64c_boot_stop_symbol = symbol;
    void (*hook)(const char *) = n64c_boot_stop_hook;
    if (hook)
        hook(symbol);
    if (native_coverage_dump) native_coverage_dump();
    n64c_boot_stopped();
}
#if defined(__LP64__) || defined(_WIN64)
/* 64-bit targets execute 64-bit integer division in hardware and omit libgcc's 32-bit helpers,
 * while manifest.json routes the N64 SDK's 64-bit division symbols to these names. */
int64_t __divdi3(int64_t a, int64_t b) { return a / b; }
int64_t __moddi3(int64_t a, int64_t b) { return a % b; }
uint64_t __udivdi3(uint64_t a, uint64_t b) { return a / b; }
uint64_t __umoddi3(uint64_t a, uint64_t b) { return a % b; }
#endif
