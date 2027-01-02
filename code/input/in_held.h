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

/**
 * Reads which of the actions are held.
 * @param map The map.
 * @param actions The action ids.
 * @param count The number of ids, at most 64.
 * @return Bit i is set while actions[i] is held.
 */
static inline uint64_t IN_HeldMask(const MoTechInputMap *map, const int *actions, size_t count)
{
    uint64_t held = 0;
    for (size_t i = 0; i < count; ++i)
        held |= motech_input_action_down(map, actions[i]) ? UINT64_C(1) << i : 0u;
    return held;
}

#endif
