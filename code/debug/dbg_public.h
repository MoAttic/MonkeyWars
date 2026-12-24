/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The diagnostic switches: one unit that reads the debug environment names when RAGE_DEBUG_SWITCHES is set.
 * Without that variable every switch reads as absent, so the product runs the same code with or without a rig.
 */
#ifndef DBG_PUBLIC_H
#define DBG_PUBLIC_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Reads the switches once at the start of the process and installs the probes the switches ask for.
 */
void Dbg_Boot(void);

#ifdef __cplusplus
}
#endif

#endif
