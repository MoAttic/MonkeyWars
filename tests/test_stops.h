/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A fake abort for tests of calls that must stop the game. Link the target with --wrap=abort and
 * include this in one unit of it: the call under test comes back here instead of ending the run. */
#ifndef TEST_STOPS_H
#define TEST_STOPS_H
#include <setjmp.h>
#include <stdbool.h>

static jmp_buf g_testStop;
static bool g_testStopArmed;

/* NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp): the name is the linker's own */
__attribute__((noreturn)) void __real_abort(void);
/* NOLINTNEXTLINE(bugprone-reserved-identifier,cert-dcl37-c,cert-dcl51-cpp): the name is the linker's own */
__attribute__((noreturn)) void __wrap_abort(void);
__attribute__((noreturn)) void __wrap_abort(void) {
    if (g_testStopArmed) {
        g_testStopArmed = false;
        longjmp(g_testStop, 1);
    }
    __real_abort();
}

/* True when call reaches abort. An abort outside such a call still ends the run. */
static inline bool Test_Stops(void (*call)(void)) {
    g_testStopArmed = true;
    if (setjmp(g_testStop) != 0)
        return true;
    call();
    g_testStopArmed = false;
    return false;
}

#endif
