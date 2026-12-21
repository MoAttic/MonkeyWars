/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The controller movie unit (dbg_tas.c) in a build with RAGE_DEBUG_SWITCHES off: no movie, no recording, no live input, no
 * hold. The run takes the controllers the host gives it, one of them. */
#include "dbg_tas.h"

void Dbg_TasPoll(IN_PadState *pad) { (void)pad; }
int Dbg_TasPads(void) { return 1; }
unsigned long Dbg_TasLiveSeq(void) { return 0; }
unsigned Dbg_TasGateEpoch(void) { return 0; }
int Dbg_TasGateSeeking(void) { return 0; }
int Dbg_TasLiveTaken(void) { return 0; }
int Dbg_TasLiveReleased(void) { return 0; }
int Dbg_TasPlaying(void) { return 0; }
long Dbg_TasPollCount(void) { return 0; }
