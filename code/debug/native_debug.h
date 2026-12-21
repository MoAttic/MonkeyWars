/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The debug flavour: a build with RAGE_DEBUG_SWITCHES on links the units that read the diagnostic switches and carry the test
 * rig (native_debug_boot.c, native_tas.c, and the units that follow them). A build with it off links the
 * <unit>_off.c file of each in its place, which holds the same functions with empty bodies. Every other unit is the same in
 * both builds and names no flavour. */
#ifndef NATIVE_DEBUG_H
#define NATIVE_DEBUG_H
#ifdef __cplusplus
extern "C" {
#endif
/* Once at the start of the process: reads the switches and installs the probes the debug flavour carries. */
void native_debug_boot(void);
#ifdef __cplusplus
}
#endif
#endif
