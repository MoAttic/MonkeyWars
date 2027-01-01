/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_screen.h"

#include <stdatomic.h>

/* The turn in force. */
static _Atomic uint32_t screen_turns;

void Com_SetScreenTurns(uint32_t turns) { atomic_store(&screen_turns, turns % 4u); }

uint32_t Com_ScreenTurns(void) { return atomic_load(&screen_turns); }

void Com_ScreenUpright(int *width, int *height) {
    if (Com_ScreenTurns() % 2u == 0u)
        return;
    const int side = *width;
    *width = *height;
    *height = side;
}
