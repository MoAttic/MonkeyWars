/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "dbg_host_boot.h"
#include "../qcommon/pack_mods.h"
#include "../client/cl_quick_match.h"
#include "debug/dbg_switches.h"
#include <errno.h>
#include <stdlib.h>

bool RageDebug_ParseSeed(const char *text, uint32_t *seed)
{
    if (!text || *text < '0' || *text > '9') return false;
    char *end = NULL;
    errno = 0;
    const unsigned long value = strtoul(text, &end, 10);
    if (*end || errno || value > UINT32_MAX) return false;
    *seed = (uint32_t)value;
    return true;
}

void RageDebug_Boot(void)
{
    uint32_t seed;
    if (RageDebug_ParseSeed(n64c_debug_env(NativeDebugQuickMatchSeed), &seed)) NativeQuickMatch_SetSeed(seed);
    Mods_SetTrace(n64c_debug_env(NativeDebugModsTrace) != NULL);
}
