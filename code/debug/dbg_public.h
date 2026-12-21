/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The diagnostic switches: one unit that reads the debug environment names when RAGE_DEBUG_SWITCHES is set.
 * Without that variable every switch reads as absent, so the product runs the same code with or without a rig.
 */
#ifndef DBG_PUBLIC_H
#define DBG_PUBLIC_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Reads the switches once at the start of the process and installs the probes the switches ask for.
 */
void Dbg_Boot(void);

/**
 * Parses a whole decimal number as a seed. Anything else (empty, a sign, trailing text, too large) is not a seed.
 * @param text Text to parse, may be nullptr.
 * @param seed Receives the seed.
 * @return True when the text is a seed.
 */
bool Dbg_ParseSeed(const char *text, uint32_t *seed);

#ifdef __cplusplus
}
#endif

#endif
