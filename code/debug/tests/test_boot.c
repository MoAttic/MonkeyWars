/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _POSIX_C_SOURCE 200809L
/* The debug switches: without RAGE_DEBUG_SWITCHES every switch reads absent, with it the ammo log probe comes from its
 * environment name. */
#include <stdlib.h>

#include "debug/dbg_probe.h"
#include "debug/dbg_public.h"
#include "debug/dbg_switches.h"
#include "test_check.h"

static int seen_slot = -1;

/**
 * Remembers the slot of the last probe call.
 *
 * @param slot Weapon slot.
 * @param count Ammo count, unused.
 */
static void remember(int slot, int count) {
    (void)count;
    seen_slot = slot;
}

/**
 * Runs the debug switch checks.
 *
 * @return Zero when every check held.
 */
int main(void) {
    unsetenv("RAGE_DEBUG_SWITCHES");
    setenv("DBG_AMMO_LOG", "1", 1);
    Test_Check(!Dbg_SwitchesOn() && !dbg_env(Dbg_DebugAmmoLog), "a set name reads absent while the gate is off");
    Dbg_Boot();
    Test_Check(!Dbg_AmmoProbe, "the gate off installs no probe");

    setenv("RAGE_DEBUG_SWITCHES", "0", 1);
    Test_Check(!Dbg_SwitchesOn(), "a gate of 0 is off");

    setenv("RAGE_DEBUG_SWITCHES", "1", 1);
    Test_Check(Dbg_SwitchesOn() && dbg_env(Dbg_DebugAmmoLog), "the gate on reads the name");
    Dbg_Boot();
    Test_Check(Dbg_AmmoProbe != nullptr, "the ammo switch installs the probe");

    Dbg_AmmoProbe = remember;
    DBG_AMMO_PROBE(2, 7);
    Test_Check(seen_slot == 2, "a set probe gets the slot");
    Dbg_AmmoProbe = nullptr;
    DBG_AMMO_PROBE(3, 1);
    Test_Check(seen_slot == 2, "an empty probe calls nothing");
    return 0;
}
