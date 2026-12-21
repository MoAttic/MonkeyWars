/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The controller movie unit (native_tas.c) in a build with RAGE_DEBUG_SWITCHES off: no movie, no recording, no live input, no
 * hold. The run takes the controllers the host gives it, one of them. */
#include "native_tas.h"

void native_tas_poll(IN_PadState *pad) { (void)pad; }
int native_tas_pads(void) { return 1; }
unsigned long native_tas_live_seq(void) { return 0; }
unsigned native_tas_gate_epoch(void) { return 0; }
int native_tas_gate_seeking(void) { return 0; }
int native_tas_live_taken(void) { return 0; }
int native_tas_live_released(void) { return 0; }
int native_tas_playing(void) { return 0; }
long native_tas_poll_count(void) { return 0; }
