/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef PORT_PLAYER_SIGHT_H
#define PORT_PLAYER_SIGHT_H

#include "COMMON/VECTOR4F.H"

/**
 * Tells how much of a turn the view of a player takes, which a raised sight lowers. A stick, a mouse and the picture between
 * two ticks all turn by it.
 * @param player The player.
 * @return 1 with no sight, and 0.307 through a full one.
 */
static inline f32 Player_LookShare(const SharedPlayer *player) {
    return 1.0f - player->smoothedZoom * 0.99f;
}

#endif
