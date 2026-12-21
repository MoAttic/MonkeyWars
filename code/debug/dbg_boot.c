/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

#include "client/cl_quick_match.h"
#include "dbg_probe.h"
#include "dbg_public.h"
#include "dbg_switches.h"

/**
 * Logs one line per change of the local player's ammo count, so a headless case reads the shots a press spent.
 *
 * @param slot Weapon slot.
 * @param count Ammo the slot holds.
 */
static void log_ammo(int slot, int count) {
    fprintf(stderr, "match: local ammo slot %d count %d\n", slot, count);
}

/**
 * Parses a whole decimal number as a seed.
 *
 * @param text Text to parse, may be nullptr.
 * @param seed Receives the seed.
 * @return True when the text is a seed.
 */
bool Dbg_ParseSeed(const char *text, uint32_t *seed) {
    if (!text || *text < '0' || *text > '9')
        return false;
    char *end = nullptr;
    errno = 0;
    const unsigned long value = strtoul(text, &end, 10);
    if (*end || errno || value > UINT32_MAX)
        return false;
    *seed = (uint32_t)value;
    return true;
}

/**
 * Reads the switches and installs the probes they ask for.
 */
void Dbg_Boot(void) {
    uint32_t seed;
    if (dbg_env(Dbg_DebugAmmoLog))
        Dbg_AmmoProbe = log_ammo;
    if (Dbg_ParseSeed(dbg_env(Dbg_DebugQuickMatchSeed), &seed))
        Dbg_QuickMatch_SetSeed(seed);
}
