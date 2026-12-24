/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>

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
 * Reads the switches and installs the probes they ask for.
 */
void Dbg_Boot(void) {
    if (dbg_env(Dbg_DebugAmmoLog))
        Dbg_AmmoProbe = log_ammo;
}
