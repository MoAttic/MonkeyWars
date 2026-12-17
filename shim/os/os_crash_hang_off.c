/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The hang watchdog seconds (os_crash_hang.c) in a build with RAGE_DEBUG_SWITCHES off: the product's own seconds. */
#include "n64c_host.h"

unsigned n64c_crash_hang_seconds(unsigned seconds)
{
    return seconds;
}
