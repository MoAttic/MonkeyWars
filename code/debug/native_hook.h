/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Optional functions: a build may or may not link them (run-on diagnostics, boot census, coverage), and the shim tests
 * the address before it calls. On ELF an undefined weak reference is NULL. On Windows (PE) it is not: the linker resolves
 * it to an unrelated default symbol, so `if (hook)` would be true and call the wrong function. The Windows build has none
 * of those builds, so there a hook's name reads as the absent function, a constant NULL of its type (NATIVE_ABSENT).
 * A function the Windows build always links but another build may not (the game's stop function) is declared plain
 * there; NATIVE_LINKED(f) is the test either way. */
#ifndef NATIVE_HOOK_H
#define NATIVE_HOOK_H
#ifdef _WIN32
#define NATIVE_ABSENT(type) ((type)0)
#define NATIVE_LINKED(function) 1
/* boot/trace.c census, used by the shim and the boot driver */
#define native_trace_event NATIVE_ABSENT(void (*)(const char *))
#define native_trace_summary NATIVE_ABSENT(void (*)(void))
#define native_trace_reach_tick NATIVE_ABSENT(void (*)(long))
#define __lsan_do_leak_check NATIVE_ABSENT(void (*)(void))
#else
#define NATIVE_LINKED(function) ((function) != 0)
void native_trace_event(const char *kind) __attribute__((weak));
void native_trace_summary(void) __attribute__((weak));
void native_trace_reach_tick(long poll) __attribute__((weak));
/* LeakSanitizer's check (linked only in the RAGE_DECOMP_SANITIZE flavour): a run that ends through _Exit skips LSan's
 * own atexit check, so the shim runs it first; it exits 23 when a leak is found. */
void __lsan_do_leak_check(void) __attribute__((weak));
#endif
#endif
