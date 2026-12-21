/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Run-on boot diagnostics. The walk build links boot/runon.c, which defines these hooks. With NATIVE_RUN_ON=1 in
 * the environment, a failure that would end the boot is recorded as one "boot-diag:" line (in boot order) and the
 * boot goes on past it wherever the failing site has a defined way on. Without the hooks (the shipped build), or
 * with run-on off, every site stops exactly as before: run-on is a diagnostic, never an acceptance path. */
#ifndef NATIVE_DIAG_H
#define NATIVE_DIAG_H
#include <stdint.h>
#include "../../shim/n64c_os.h"
#include "native_hook.h"
/* A named stop (the text after "boot-missing: "). can_continue: the site has a way on (skip the task, return 0,
 * leave the bytes raw). Returns 1 when the boot goes on; 0 means the site stops as before (when run-on is active it
 * has then also printed the run's failure list). */
#ifdef _WIN32
/* The Windows build links no run-on diagnostics (native_hook.h): each hook is an absent function. n64c_boot_missing is the game's
 * own (boot/missing.c) and always linked. */
#define native_diag_stop NATIVE_ABSENT(int (*)(const char *,int))
#define native_diag_missing NATIVE_ABSENT(int (*)(const char *))
#define n64c_diag_fault NATIVE_ABSENT(int (*)(int,void *,void *))
#define native_diag_code_pointer NATIVE_ABSENT(int (*)(uint32_t,void *))
#define native_diag_layout NATIVE_ABSENT(void (*)(const char *,uint32_t,uint32_t,const void *))
#define native_diag_rendered_frame NATIVE_ABSENT(void (*)(void))
long long n64c_boot_missing(const char *symbol);
#else
int native_diag_stop(const char *subject,int can_continue) __attribute__((weak));
/* A call into original code the boot has not linked (a generated stop function). Returns 1 when the call returns 0
 * to its caller and the boot goes on. */
int native_diag_missing(const char *symbol) __attribute__((weak));
/* A CPU fault (SIGSEGV, SIGBUS, SIGFPE, SIGILL) no other handler owns. info is a siginfo_t, context a ucontext_t.
 * Returns 1 when the context was rewritten so that the boot resumes (the faulting function returns 0). */
int n64c_diag_fault(int signal_number,void *info,void *context) __attribute__((weak));
/* A call through a code pointer to a guest address: the context is at the faulting fetch, so the call returns 0. */
int native_diag_code_pointer(uint32_t address,void *context) __attribute__((weak));
/* A guest DMA or unpack whose bytes no byte-order row covers: rom/bytes is the uncovered part, ram where it went. */
void native_diag_layout(const char *what,uint32_t rom,uint32_t bytes,const void *ram) __attribute__((weak));
/* Completed graphics work reached a host frame boundary. Re-presenting the same
 * work, audio alone, or rendering without returning to the host is not progress. */
void native_diag_rendered_frame(void) __attribute__((weak));
/* The named boot stop (boot/missing.c). Linked in the boot driver only. */
long long n64c_boot_missing(const char *symbol) __attribute__((weak));
#endif
#endif
