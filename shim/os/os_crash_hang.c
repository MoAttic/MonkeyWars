/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The crash handler's hang watchdog seconds in the debug flavour (n64c_host.h), linked in place of os_crash_hang_off.c. */
#include "../../code/debug/native_debug_switches.h"
#include "n64c_host.h"
#include <stdbool.h>
#include <stdlib.h>

static bool g_named;
static unsigned g_named_seconds;

void n64c_crash_hang_set(unsigned seconds)
{
    g_named = true;
    g_named_seconds = seconds;
}

/* The seconds the run named, else RAGE_CRASH_HANG=N: a run on a loaded host raises the hang watchdog's seconds (0 turns it
 * off), so contention is not a hang. */
unsigned n64c_crash_hang_seconds(unsigned seconds)
{
    if (g_named) return g_named_seconds;
    const char *text = n64c_debug_env(N64cDebugCrashHang);
    return text ? (unsigned)strtoul(text, NULL, 10) : seconds;
}
