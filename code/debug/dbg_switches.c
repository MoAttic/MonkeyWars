/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "dbg_switches.h"

#include <stdlib.h>
#include <string.h>

/**
 * Tells whether the debug switches are on.
 *
 * @return True when RAGE_DEBUG_SWITCHES is set, not empty and not 0.
 */
bool Dbg_SwitchesOn(void) {
#ifdef RAGE_DEBUG_SWITCHES
    const char *gate = getenv("RAGE_DEBUG_SWITCHES");
    return gate && *gate && strcmp(gate, "0") != 0;
#else
    return false;
#endif
}

/**
 * Reads one diagnostic switch from the environment.
 *
 * @param option The switch.
 * @return The environment text, or nullptr when the switches are off, the option is unknown, or the variable is unset
 * or empty.
 */
const char *dbg_env(DbgSwitch option) {
#ifdef RAGE_DEBUG_SWITCHES
    static const char *const names[] = {
        [Dbg_DebugAmmoLog] = "DBG_AMMO_LOG",     [IN_DebugInputLog] = "IN_INPUT_LOG",
        [IN_DebugKeyScript] = "IN_KEY_SCRIPT",   [IN_DebugVirtualPads] = "IN_VIRTUAL_PADS",
        [IN_DebugVpadScript] = "IN_VPAD_SCRIPT",
    };
    if (!Dbg_SwitchesOn() || (unsigned)option >= sizeof names / sizeof *names)
        return nullptr;
    const char *value = getenv(names[option]);
    return value && *value ? value : nullptr;
#else
    (void)option;
    return nullptr;
#endif
}
