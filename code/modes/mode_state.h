/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one match of a mode in this process. mode_bridge.c runs it, and mode_state.c answers what the game asks of it.
 */
#ifndef MODES_MODE_STATE_H
#define MODES_MODE_STATE_H

#include "modes/mode_host.h"

/** The match. It is zeroed during a match type of the cartridge. */
extern ModeHost g_mode_host;

#endif
