/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The native FCSR boundary on every host the game ships for, with no POSIX process calls, so the same file runs on
 * Linux and on Windows (under wine when cross built). A host without the native boundary stops with
 * "boot-missing: system-FPU-platform" (exit 78) at the first call, which is the failure this test exists to catch. */
#include "../core/n64c_system.h"
#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr,"FAIL:%d:%s\n",__LINE__,#x); exit(1); } } while (0)

#ifdef _WIN32
/* The game's named stop (boot/missing.c), which the shim names without a weak reference on Windows (native_diag.h). */
long long n64c_boot_missing(const char *symbol)
{
    fprintf(stderr,"boot-missing: %s\n",symbol);
    _Exit(78);
}
#endif

int main(void)
{
    fenv_t host;
    CHECK(fegetenv(&host)==0);
    /* A guest thread starts in the OS mode osInitialize leaves: flush to zero, invalid-operation trap enabled, nearest. */
    n64c_fpu_thread_start();
    CHECK(n64c_fpu_get_control()==0x01000800u);
    CHECK(fegetround()==FE_TONEAREST);
    /* Rounding toward zero with the divide-by-zero trap: the previous word comes back, the new one reads back exactly. */
    CHECK(n64c_fpu_set_control(0x01000401u)==0x01000800u);
    CHECK(n64c_fpu_get_control()==0x01000401u);
    CHECK(fegetround()==FE_TOWARDZERO);
    /* No traps, upward, no flush. */
    CHECK(n64c_fpu_set_control(0x2u)==0x01000401u);
    CHECK(n64c_fpu_get_control()==0x2u);
    CHECK(fegetround()==FE_UPWARD);
    n64c_system_reset();
    CHECK(fesetenv(&host)==0);
    printf("native FPU checks=%u\n",checks);
    return 0;
}
