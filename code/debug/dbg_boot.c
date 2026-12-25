/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <stdio.h>

#include "dbg_probe.h"
#include "dbg_public.h"
#include "dbg_switches.h"

/** The ammo counters of the heads up display. */
enum { AMMO_SLOTS = 3 };

/**
 * Logs one line per change of the local player's ammo count, so a headless case reads the shots a press spent. A slot
 * outside the counters or a negative count is logged as refused, never as a count.
 *
 * @param slot Weapon slot, 0 to 2.
 * @param count Ammo the slot holds.
 */
static void log_ammo(int slot, int count) {
    if (slot < 0 || slot >= AMMO_SLOTS || count < 0) {
        (void)fprintf(stderr, "match: refused ammo slot %d count %d\n", slot, count);
        return;
    }
    (void)fprintf(stderr, "match: local ammo slot %d count %d\n", slot, count);
}

/**
 * Reads the switches and installs the probes they ask for.
 */
void Dbg_Boot(void) {
    if (dbg_env(Dbg_DebugAmmoLog))
        Dbg_AmmoProbe = log_ammo;
}
