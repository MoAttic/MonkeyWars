/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game layer's part of the debug flavour (shim/native_debug.h): a build with RAGE_DEBUG_SWITCHES on links debug_boot.c, which
 * reads the diagnostic switches the game layer answers to and sets them on the product code through its own functions. A
 * build with it off links debug_boot_off.c, the same function with an empty body. */
#ifndef MONKEYWARS_DEBUG_BOOT_H
#define MONKEYWARS_DEBUG_BOOT_H
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
/* Once at the start of the process, before the game runs. */
void RageDebug_Boot(void);
/* A whole decimal number is a seed. Anything else (empty, a sign, trailing text, too large) is not. */
bool RageDebug_ParseSeed(const char *text, uint32_t *seed);
#ifdef __cplusplus
}
#endif
#endif
