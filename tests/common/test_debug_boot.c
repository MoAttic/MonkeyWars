/* SPDX-License-Identifier: GPL-3.0-or-later */
#define _POSIX_C_SOURCE 200809L
/* The game layer's part of the debug flavour: the quick match seed and the mods trace come from the diagnostic switches, are
 * set on the product code through its own functions, and a value that is no whole number sets nothing. */
#include "../../code/debug/dbg_host_boot.h"
#include "../test_check.h"
#include <stdlib.h>

static int seed_calls;
static uint32_t seed_given;
static int trace_calls;
static bool trace_given;

void NativeQuickMatch_SetSeed(uint32_t seed) {
    seed_calls++;
    seed_given = seed;
}

void Mods_SetTrace(bool on) {
    trace_calls++;
    trace_given = on;
}

int main(void) {
    uint32_t seed = 99;
    Test_Check(RageDebug_ParseSeed("42", &seed) && seed == 42, "a whole number is a seed");
    Test_Check(RageDebug_ParseSeed("4294967295", &seed) && seed == 4294967295u, "the largest seed");
    Test_Check(!RageDebug_ParseSeed("4294967296", &seed), "a seed past 32 bits is refused");
    Test_Check(!RageDebug_ParseSeed("", &seed), "an empty text is no seed");
    Test_Check(!RageDebug_ParseSeed(NULL, &seed), "no text is no seed");
    Test_Check(!RageDebug_ParseSeed("-1", &seed), "a sign is no seed");
    Test_Check(!RageDebug_ParseSeed("12x", &seed), "trailing text is no seed");

    unsetenv("RAGE_QUICKMATCH_SEED");
    unsetenv("RAGE_MODS_TRACE");
    RageDebug_Boot();
    Test_Check(seed_calls == 0, "no switch, no seed");
    Test_Check(trace_calls == 1 && !trace_given, "no switch, the trace is set off");

    setenv("RAGE_QUICKMATCH_SEED", "5", 1);
    setenv("RAGE_MODS_TRACE", "1", 1);
    RageDebug_Boot();
    Test_Check(seed_calls == 1 && seed_given == 5, "the switch sets the seed");
    Test_Check(trace_calls == 2 && trace_given, "the switch sets the trace on");

    setenv("RAGE_QUICKMATCH_SEED", "five", 1);
    RageDebug_Boot();
    Test_Check(seed_calls == 1, "a seed that is no number sets nothing");
    return 0;
}
