/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The boot's hook for function replay, in the debug flavour (native_debug.h): NATIVE_REPLAY=PLAN runs the recorded calls of the plan
 * (replay.c, `decomp behave --replay`) on the loaded image instead of booting the game. Linked only when RAGE_DEBUG_SWITCHES is
 * on, with replay.c, in place of replay_boot_off.c. */
#include "../../code/debug/native_debug_switches.h"

int native_replay_run(const char *plan);

int native_replay_boot(int *result)
{
    const char *plan = n64c_debug_env(NativeDebugReplay);
    if (!plan || !*plan) return 0;
    *result = native_replay_run(plan);
    return 1;
}
