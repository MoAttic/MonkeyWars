/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The host FPU scope: host code that runs on a guest thread (device callbacks, RSP tasks, the present path, the AI
 * sinks) executes host work, not guest CPU instructions. It must not inherit the guest's CPU traps or
 * rounding mode, nor leak host exception flags back into the guest (n64c_fpu_get_control stops on any set flag: the port
 * does not model FCSR cause/flag bits).
 *
 * N64C_HOST_FPU_SCOPE() as a declaration saves the guest environment and runs the rest of its block in FE_DFL_ENV. The
 * guest environment comes back when the block ends by any way out of it (end, return, break, goto), so no early exit can
 * leave the guest without its environment and no caller has a leave to forget. Scopes nest: each restores what it saved.
 * A longjmp out of a scope is not a way out the guest takes. */
#ifndef N64C_HOST_FPU_H
#define N64C_HOST_FPU_H
#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { fenv_t guest; } N64cHostFpuScope;

__attribute__((no_instrument_function, unused)) static N64cHostFpuScope n64c_host_fpu_scope_begin(void)
{
    N64cHostFpuScope scope;
    if (fegetenv(&scope.guest) == 0 && fesetenv(FE_DFL_ENV) == 0) return scope;
    fprintf(stderr, "boot-missing: host-FPU-enter\n");
    _Exit(78);
}
__attribute__((no_instrument_function, unused)) static void n64c_host_fpu_scope_end(N64cHostFpuScope *scope)
{
    if (fesetenv(&scope->guest) == 0) return;
    fprintf(stderr, "boot-missing: host-FPU-leave\n");
    _Exit(78);
}
#define N64C_HOST_FPU_SCOPE() \
    N64cHostFpuScope host_fpu_scope __attribute__((cleanup(n64c_host_fpu_scope_end), unused)) = n64c_host_fpu_scope_begin()
#endif
