/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _POSIX_C_SOURCE 200809L
/* The debug switches: without RAGE_DEBUG_SWITCHES every switch reads absent, with it the quick match seed and the ammo
 * log probe come from their environment names, and a seed that is no whole number sets nothing. */
#include <stdlib.h>

#include "debug/dbg_probe.h"
#include "debug/dbg_public.h"
#include "debug/dbg_switches.h"
#include "test_check.h"

static int seed_calls;
static uint32_t seed_given;
static int seen_slot = -1;

/**
 * Stand in for the client's seed setter: counts the calls and keeps the seed.
 *
 * @param seed The seed Dbg_Boot read.
 */
void Dbg_QuickMatch_SetSeed(uint32_t seed) {
    seed_calls++;
    seed_given = seed;
}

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
    uint32_t seed = 99;
    Test_Check(Dbg_ParseSeed("42", &seed) && seed == 42, "a whole number is a seed");
    Test_Check(Dbg_ParseSeed("4294967295", &seed) && seed == 4294967295u, "the largest seed");
    Test_Check(!Dbg_ParseSeed("4294967296", &seed), "a seed past 32 bits is refused");
    Test_Check(!Dbg_ParseSeed("", &seed), "an empty text is no seed");
    Test_Check(!Dbg_ParseSeed(nullptr, &seed), "no text is no seed");
    Test_Check(!Dbg_ParseSeed("-1", &seed), "a sign is no seed");
    Test_Check(!Dbg_ParseSeed("12x", &seed), "trailing text is no seed");

    unsetenv("RAGE_DEBUG_SWITCHES");
    setenv("RAGE_QUICKMATCH_SEED", "5", 1);
    Test_Check(!Dbg_SwitchesOn() && !dbg_env(Dbg_DebugQuickMatchSeed), "a set name reads absent while the gate is off");
    Dbg_Boot();
    Test_Check(seed_calls == 0 && !Dbg_AmmoProbe, "the gate off sets no seed and installs no probe");

    setenv("RAGE_DEBUG_SWITCHES", "0", 1);
    Test_Check(!Dbg_SwitchesOn(), "a gate of 0 is off");

    setenv("RAGE_DEBUG_SWITCHES", "1", 1);
    setenv("DBG_AMMO_LOG", "1", 1);
    Test_Check(Dbg_SwitchesOn() && dbg_env(Dbg_DebugQuickMatchSeed), "the gate on reads the name");
    Dbg_Boot();
    Test_Check(seed_calls == 1 && seed_given == 5, "the switch sets the seed");
    Test_Check(Dbg_AmmoProbe != nullptr, "the ammo switch installs the probe");

    Dbg_AmmoProbe = remember;
    DBG_AMMO_PROBE(2, 7);
    Test_Check(seen_slot == 2, "a set probe gets the slot");
    Dbg_AmmoProbe = nullptr;
    DBG_AMMO_PROBE(3, 1);
    Test_Check(seen_slot == 2, "an empty probe calls nothing");

    setenv("RAGE_QUICKMATCH_SEED", "five", 1);
    Dbg_Boot();
    Test_Check(seed_calls == 1, "a seed that is no number sets nothing");
    return 0;
}
