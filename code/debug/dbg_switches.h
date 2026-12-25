/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The names of the diagnostic environment switches.
 */
#ifndef DBG_SWITCHES_H
#define DBG_SWITCHES_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Every diagnostic switch the product knows. */
typedef enum DbgSwitch {
    Dbg_DebugAmmoLog,
    IN_DebugInputLog,
    IN_DebugKeyScript,
    IN_DebugVirtualPads,
    IN_DebugVpadScript,
} DbgSwitch;

/**
 * Tells whether the debug switches are on: the environment names RAGE_DEBUG_SWITCHES with a value that is not empty and not 0.
 * @return True when the switches are on.
 */
bool Dbg_SwitchesOn(void);

/**
 * Reads one switch.
 * @param option The switch.
 * @return The environment text, or nullptr when the switches are off, the option is unknown, or the variable is unset
 * or empty.
 */
const char *dbg_env(DbgSwitch option);

#ifdef __cplusplus
}
#endif

#endif
