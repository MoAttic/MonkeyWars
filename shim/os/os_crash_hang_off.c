/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The hang watchdog seconds (os_crash_hang.c) in a build with RAGE_DEBUG_SWITCHES off: the product's own seconds, or the
 * seconds the run itself named (n64c_crash_hang_set). */
#include "n64c_host.h"
#include <stdbool.h>

static bool g_named;
static unsigned g_named_seconds;

void n64c_crash_hang_set(unsigned seconds)
{
    g_named = true;
    g_named_seconds = seconds;
}

unsigned n64c_crash_hang_seconds(unsigned seconds)
{
    return g_named ? g_named_seconds : seconds;
}
