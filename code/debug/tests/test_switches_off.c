/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The product build, without the debug switches: the environment opens nothing. */
#include <stdlib.h>

#include "debug/dbg_probe.h"
#include "debug/dbg_public.h"
#include "debug/dbg_switches.h"
#include "test_check.h"

/**
 * Runs the checks of the compiled out switches.
 *
 * @return Zero when every check held.
 */
int main(void) {
    Test_Check(setenv("RAGE_DEBUG_SWITCHES", "1", 1) == 0 && setenv("DBG_AMMO_LOG", "1", 1) == 0,
               "the environment is set");
    Test_Check(!Dbg_SwitchesOn(), "the gate name is ignored");
    for (int option = Dbg_DebugAmmoLog; option <= IN_DebugVpadScript; ++option)
        Test_Check(!dbg_env((DbgSwitch)option), "every switch reads absent");
    Dbg_Boot();
    Test_Check(!Dbg_AmmoProbe, "no probe is installed");
    return 0;
}
