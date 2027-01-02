/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The held actions of one MoTech input map as one flat bit mask, so a tick reads them once and every later query is
 * a bit test. It knows no seat, menu or pad of this game: any MoTech game can take it as it is.
 */
#ifndef IN_HELD_H
#define IN_HELD_H

#include <stddef.h>
#include <stdint.h>

#include "motech/input.h"

/** The words a mask of count actions takes. */
#define IN_HELD_WORDS(count) (((size_t)(count) + 63u) / 64u)

/**
 * Reads which of the actions are held.
 * @param map The map.
 * @param actions The action ids.
 * @param count The number of ids.
 * @param held Receives IN_HELD_WORDS(count) words. Bit i % 64 of word i / 64 is set while actions[i] is held.
 */
static inline void IN_HeldMask(const MoTechInputMap *map, const int *actions, size_t count, uint64_t *held)
{
    for (size_t i = 0; i < count; ++i) {
        if (i % 64u == 0u)
            held[i / 64u] = 0;
        if (motech_input_action_down(map, actions[i]))
            held[i / 64u] |= UINT64_C(1) << (i % 64u);
    }
}

#endif
