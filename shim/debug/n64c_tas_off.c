/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The controller movie unit (n64c_tas.c) in a build with RAGE_DEBUG_SWITCHES off: no movie, no recording, no live input, no
 * hold. The run takes the controllers the host gives it, one of them, and is never asked for a picture. */
#include "n64c_tas.h"

void n64c_tas_poll(OSContPad *pad) { (void)pad; }
int n64c_tas_pads(void) { return 1; }
long n64c_tas_take_shot(void) { return -1; }
const char *n64c_tas_shot_dir(void) { return NULL; }
int n64c_tas_shot_window(long poll) { (void)poll; return 0; }
FILE *n64c_tas_draw_trace(void) { return NULL; }
unsigned long n64c_tas_live_seq(void) { return 0; }
unsigned n64c_tas_gate_epoch(void) { return 0; }
int n64c_tas_gate_seeking(void) { return 0; }
int n64c_tas_live_taken(void) { return 0; }
int n64c_tas_live_released(void) { return 0; }
int n64c_tas_playing(void) { return 0; }
long n64c_tas_poll_count(void) { return 0; }
