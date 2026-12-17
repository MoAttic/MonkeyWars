/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The crash handler's hang watchdog seconds in the debug flavour (n64c_host.h), linked in place of os_crash_hang_off.c. */
#include "../debug/n64c_debug_switches.h"
#include "n64c_host.h"
#include <stdlib.h>

/* RAGE_CRASH_HANG=N: a run on a loaded host raises the hang watchdog's seconds (0 turns it off), so contention is not a hang. */
unsigned n64c_crash_hang_seconds(unsigned seconds)
{
    const char *text = n64c_debug_env(N64cDebugCrashHang);
    return text ? (unsigned)strtoul(text, NULL, 10) : seconds;
}
